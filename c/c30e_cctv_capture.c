#include "c30e_cctv_capture.h"

#include <limits.h>
#include <pthread.h>
#include <string.h>
#include <time.h>

#if C30E_CCTV_COMPILE_ENABLED
#include <stdlib.h>
#endif

#define CAPTURE_EVIDENCE_VERSION 1u
#define CLEANUP_ATTEMPT_LIMIT 2u
#define COMPUTE_TASK_LIMIT 726u
#define COMPUTE_STACK_LIMIT 4u

/*
 * E2.3c1-A-R2 R1-F01 supported topology binding (contract §1.4): the typed
 * computational profile binds to the currently supported Qwen3.6-35B-A3B
 * configuration in qwen36.c, whose layer default is interleaved attention,
 * is_attn[i] = (i % 4 == 3), over 40 layers (10 Attention layers 3,7,...,39
 * and 30 DeltaNet layers). Configurations outside this binding (different
 * layer count, attention/DeltaNet split or phase) are not covered by the
 * profile: such observations are explicitly refused rather than silently
 * substituted with an assumed topology.
 */
enum {
    C30E_CAPTURE_TOPOLOGY_LAYERS = 40u,
    C30E_CAPTURE_TOPOLOGY_ATTENTION_PERIOD = 4u,
    C30E_CAPTURE_TOPOLOGY_ATTENTION_PHASE = 3u
};

typedef struct {
    uint64_t id, parent, started;
    uint64_t rows;
    uint32_t forward, layer;
    uint8_t kind, phase;
} capture_frame;

/* E2.3c1-M0: additive GPU command sub-scope. The command slot table is
 * fixed-size (2 forwards x C30E_GPU_CAP_MAX commands); no per-command
 * allocation, no new synchronization, no lifecycle-accounting change.
 * GPU scope closure lives only in the bounded metadata exposed by
 * c30e_cctv_capture_get_gpu_scope — never in a recorder event. */
#define GPU_COMMAND_SLOTS (2u * C30E_GPU_CAP_MAX)

enum {
    GPU_CMD_PENDING = 0u,             /* published: settlement obligation open */
    GPU_CMD_SETTLED_CONSUMED = 1u,
    GPU_CMD_SETTLED_DISCARDED = 2u,
    GPU_CMD_SETTLED_UNAVAILABLE = 3u, /* mixed reconciliation: no command-level disposition */
    GPU_CMD_CLOSED_UNPUBLISHED = 4u,  /* refused/error/unknown: no settlement obligation */
    GPU_CMD_UNRESOLVED = 5u           /* parent/request closed while pending */
};

typedef struct {
    /* E2.3c1-M0R2 (obligation 4): bounded typed settlement token carrying
     * the FULL adapter-owned capture/request identity plus the run-local
     * command identity. Settlement compares the complete identity exactly
     * — no hashed compression, no hash-induced aliasing. The all-zero
     * token (command_id == 0) names no obligation. */
    c30e_cctv_gpu_token token;
    uint64_t task_id;          /* footage command task identity (unchanged) */
    uint64_t parent_task;
    uint32_t forward_id;       /* admitted forward identity (header) */
    uint32_t command_id;       /* run-local, nonzero (1..GPU_COMMAND_SLOTS) */
    uint64_t published_units;  /* covered_units at publication (0 = unpublished) */
    /* E2.3c1-M0R2 (obligation 1): exact expected work units per output
     * slice, derived at the publication boundary from the command's
     * uniform synchronous geometry (covered_units / dispatch_count, which
     * must divide exactly). 0 = no settlement obligation. */
    uint64_t slice_units;
    uint64_t consumed_units;
    uint64_t discarded_units;
    uint8_t forward_index;     /* 1-based admitted forward */
    uint8_t kind;
    uint8_t state;
    uint8_t phase;
    /* E2.3c1-M0R (M0-F04) + M0R2 (obligation 3): set when the recorded
     * facts leave the command explicitly incompletely observed (unknown
     * submission, unknown or OTHER observed terminal, unknown effective
     * terminal, or unknown publication). Such a command is never
     * represented as completely observed by scope closure. */
    uint8_t observation_incomplete;
    uint8_t reserved_slot[3];
    /* E2.3c1-M0R (M0-F02): bounded slice-identity bitmap. Bit slice_id-1
     * marks a settled published output slice (slice_id 1..dispatch_count,
     * dispatch_count <= 512). A slice settles at most once with exactly
     * its derived units, so a repeated settlement of one slice is
     * distinguishable from the settlement of a different slice.
     * Fixed-size; no per-command allocation. */
    uint64_t settled_slices[8];
    c30e_cctv_gpu_command_facts facts;
} gpu_command_slot;

enum {
    CLEANUP_RETIRE = 1u << 0,
    CLEANUP_DISCARD = 1u << 1,
    CLEANUP_UNBIND = 1u << 2,
    CLEANUP_SHUTDOWN = 1u << 3
};

enum {
    CAPTURE_FAIL_INIT = 1u << 0,
    CAPTURE_FAIL_REGISTER = 1u << 1,
    CAPTURE_FAIL_BIND = 1u << 2,
    CAPTURE_FAIL_COLLECT = 1u << 3,
    CAPTURE_FAIL_RETIRE = 1u << 4,
    CAPTURE_FAIL_DISCARD = 1u << 5,
    CAPTURE_FAIL_UNBIND = 1u << 6,
    CAPTURE_FAIL_SHUTDOWN = 1u << 7,
    CAPTURE_FAIL_COMMIT = 1u << 8
};

struct c30e_cctv_capture {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_state state;
    c30e_cctv_capture_status status;
    c30e_cctv_capture_status quality_status;
    c30e_cctv_capture_identity identity;
    c30e_cctv_run_manifest manifest;
    c30e_cctv_sink sink;
    c30e_cctv_evidence *evidence;
    pthread_t owner;
    uint64_t identity_cursor;
    uint64_t emission_attempts;
    uint64_t emission_refusals;
    uint64_t aggregate_allocation_bound;
    uint64_t sink_allocation_bytes;
    uint32_t cleanup_error_mask;
    uint8_t owner_set;
    uint8_t recorder_owned;
    uint8_t producer_registered;
    uint8_t producer_retired;
    uint8_t collector_bound;
    uint8_t collector_unbound;
    uint8_t recorder_shutdown;
    uint8_t emission_loss;
    uint8_t collection_failure;
    uint8_t sink_overflow;
    uint8_t discarded_events;
    uint8_t abandoned;
    uint8_t collect_calls;
    uint8_t cleanup_attempts[4];
    uint32_t producer_id;
    uint32_t compute_events, forward_count, current_forward;
    /* Layer/operation envelope events emitted in the current forward. The
     * per-layer seen arrays hard-cap this at 120 per forward (40 layers +
     * 40 operations + 40 MoE begins); the >360 backstop below is a
     * deliberately loose secondary bound. The global COMPUTE_TASK_LIMIT
     * remains the hard two-forward bound. This counter is per forward so
     * the second admitted forward is not rejected by the first forward's
     * emission. */
    uint32_t forward_events;
    /* E2.3c1-A-R4 R3-F01: request lifecycle accounting. The typed
     * computational profile reserves three lifecycle records: two
     * nonterminal request admission records and one DEDICATED request
     * terminal record. `lifecycle_nonterminal` counts nonterminal
     * records; `lifecycle_terminal` marks that the dedicated terminal
     * slot has been consumed. Pre-forward emissions run in accepted
     * legacy mode (counted, not refused); once the typed profile is
     * engaged the terminal reservation is protected: nonterminal records
     * may consume only the two nonterminal slots, the terminal is
     * emittable exactly once, and no further forward is admitted after
     * the terminal. Legacy contexts outside the typed profile are
     * unchanged. */
    uint32_t lifecycle_nonterminal;
    uint8_t lifecycle_terminal;
    uint8_t seen_layers[2][40], seen_operations[2][40], seen_moe[2][40];
    uint8_t detailed_closed, stack_size;
    capture_frame stack[COMPUTE_STACK_LIMIT];
    /* E2.3c1-M0 GPU sub-scope (additive; accepted CPU paths unchanged). */
    uint8_t gpu_admitted;
    uint8_t gpu_observation_failure;
    uint8_t gpu_cap;               /* 1..C30E_GPU_CAP_MAX when admitted */
    uint8_t gpu_reserved;
    uint32_t gpu_device_id;        /* profile-bound logical identity */
    uint32_t gpu_queue_id;         /* profile-bound logical identity */
    uint32_t gpu_command_cursor;   /* run-local command identity source */
    uint32_t gpu_forward_commands[2];
    uint8_t gpu_admission_closed[2];
    uint8_t gpu_closure[2];
    uint8_t gpu_reserved2[6];
    uint32_t gpu_events;
    uint32_t gpu_settled;
    uint32_t gpu_closed_unpublished;
    uint32_t gpu_unresolved;
    uint32_t gpu_mixed;
    uint32_t gpu_incomplete;
    uint32_t gpu_settlement_refusals;
    uint32_t gpu_admission_refusals;
    uint32_t gpu_timing_partial;
    /* E2.3c1-M0R (M0-F01): fixture-only effective-error injection census
     * (test entry only; exposed as commands_injected). */
    uint32_t gpu_injected;
    gpu_command_slot gpu_commands[GPU_COMMAND_SLOTS];
    c30e_cctv_capture_scope scope;
};

static c30e_cctv_capture g_disabled_context = {
    .state = C30E_CCTV_CAPTURE_STATE_DISABLED,
    .status = C30E_CCTV_CAPTURE_DISABLED,
    .quality_status = C30E_CCTV_CAPTURE_DISABLED
};

#ifdef C30E_CCTV_CAPTURE_TEST
static uint32_t g_test_fail_operations;
static uint64_t g_test_identity_cursor;
static uint64_t g_test_adapter_allocation_count;
static uint64_t g_test_fail_allocation_index;
static int g_test_fail_clock;
static uint64_t g_test_force_clock_ns;
static int g_test_force_clock_enabled;
/* Isolated qualification-phase markers. Last-value semantics: one capture at
 * a time. These are measurement infrastructure only; they never influence
 * admission, emission or cleanup decisions. */
static uint64_t g_test_phase_ns[C30E_CAPTURE_PHASE_COUNT];

/* Marker clock: independent of observation clock failure injection. */
static uint64_t phase_clock_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0 ||
        ts.tv_sec < 0 || ts.tv_nsec < 0 || ts.tv_nsec >= 1000000000L)
        return 0;
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static void mark_phase(int index) {
    if (index >= 0 && index < C30E_CAPTURE_PHASE_COUNT)
        g_test_phase_ns[index] = phase_clock_ns();
}
#endif

#if C30E_CCTV_COMPILE_ENABLED
static bool test_fail_allocation(void) {
#ifdef C30E_CCTV_CAPTURE_TEST
    g_test_adapter_allocation_count++;
    if (g_test_fail_allocation_index == g_test_adapter_allocation_count) {
        g_test_fail_allocation_index = 0;
        return true;
    }
#endif
    return false;
}

static void *capture_calloc(size_t count, size_t size) {
    if (test_fail_allocation()) return NULL;
    return calloc(count, size);
}

static bool checked_add_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (!out || a > UINT64_MAX - b) return false;
    *out = a + b;
    return true;
}

static bool checked_mul_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (!out || (b != 0 && a > UINT64_MAX / b)) return false;
    *out = a * b;
    return true;
}

static uint32_t normalized_ring_capacity(uint32_t requested) {
    if (requested < C30E_CCTV_RING_MIN_CAPACITY ||
        requested > C30E_CCTV_RING_MAX_CAPACITY) return 0;
    uint32_t value = C30E_CCTV_RING_MIN_CAPACITY;
    while (value < requested) {
        if (value > C30E_CCTV_RING_MAX_CAPACITY / 2u) return 0;
        value <<= 1;
    }
    return value;
}

/* True only for the Attention layers of the supported interleaved
 * topology binding (contract §1.4 / R1-F01). */
static bool capture_topology_is_attention(uint32_t layer) {
    return layer < C30E_CAPTURE_TOPOLOGY_LAYERS &&
           (layer % C30E_CAPTURE_TOPOLOGY_ATTENTION_PERIOD) ==
               C30E_CAPTURE_TOPOLOGY_ATTENTION_PHASE;
}

/* E2.3c1-A-R4 R3-F01: the typed lifecycle reservation is three records —
 * two nonterminal request admission records plus one dedicated request
 * terminal record — preserving the approved 726 computational + 3
 * lifecycle + 76 reserved C30d + 218 unallocated budget. */
#define LIFECYCLE_NONTERMINAL_RESERVATION 2u
#define LIFECYCLE_TERMINAL_RESERVATION    1u

/*
 * Request lifecycle record classification. COMPLETED and CANCELLED are the
 * normal/cancelled request-terminal outcomes (contract §5.1 terminal
 * dispositions); every other allowlisted state is nonterminal. The
 * terminal slot is dedicated: no nonterminal record may consume it.
 */
static bool capture_lifecycle_is_terminal(c30e_task_state task_state) {
    return task_state == C30E_TASK_COMPLETED ||
           task_state == C30E_TASK_CANCELLED;
}

static bool next_identity(c30e_cctv_capture *ctx, uint64_t max_value,
                          uint64_t *out) {
    if (!ctx || !out || ctx->identity_cursor == 0 ||
        ctx->identity_cursor > max_value) return false;
    *out = ctx->identity_cursor;
    if (ctx->identity_cursor == UINT64_MAX) {
        ctx->identity_cursor = 0;
    } else {
        ctx->identity_cursor++;
    }
    return true;
}
#endif

void c30e_cctv_capture_config_set_defaults(c30e_cctv_capture_config *cfg) {
    if (!cfg) return;
    cfg->ring_capacity = 1024u;
    cfg->sink_capacity = 1023u;
    cfg->byte_budget = C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX;
    cfg->recorder_byte_budget = C30E_CCTV_CAPTURE_RECORDER_BUDGET_DEFAULT;
    cfg->runtime_tier = C30E_CCTV_TIER_OFF;
}

void c30e_cctv_capture_context_init(c30e_cctv_capture **out,
                                   const c30e_cctv_capture_config *cfg_in) {
    if (!out) return;
    *out = NULL;

    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    if (cfg_in) cfg = *cfg_in;

    if (!C30E_CCTV_COMPILE_ENABLED || cfg.runtime_tier == C30E_CCTV_TIER_OFF) {
        *out = &g_disabled_context;
        return;
    }

#if C30E_CCTV_COMPILE_ENABLED
    uint32_t actual_ring = normalized_ring_capacity(cfg.ring_capacity);
    if (!actual_ring ||
        (cfg.runtime_tier != C30E_CCTV_TIER_BASELINE &&
         cfg.runtime_tier != C30E_CCTV_TIER_DETAILED) ||
        cfg.sink_capacity == 0 ||
        cfg.sink_capacity > C30E_CCTV_RING_MAX_CAPACITY ||
        cfg.byte_budget == 0 ||
        cfg.byte_budget > C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX ||
        cfg.recorder_byte_budget == 0 ||
        cfg.recorder_byte_budget > cfg.byte_budget) return;

#ifndef C30E_CCTV_CAPTURE_TEST
    if (cfg.sink_capacity < actual_ring - 1u) return;
#endif

    cfg.ring_capacity = actual_ring;
    uint64_t sink_bytes = 0;
    uint64_t total = cfg.recorder_byte_budget;
    bool size_ok =
        checked_mul_u64(cfg.sink_capacity, sizeof(c30e_cctv_event), &sink_bytes) &&
        checked_add_u64(total, sink_bytes, &total) &&
        checked_add_u64(total, sizeof(c30e_cctv_capture), &total) &&
        checked_add_u64(total, sizeof(c30e_cctv_evidence), &total);
    if (!size_ok || total > cfg.byte_budget) return;

    c30e_cctv_capture *ctx = capture_calloc(1, sizeof(*ctx));
    if (!ctx) return;
    ctx->evidence = capture_calloc(1, sizeof(*ctx->evidence));
    if (!ctx->evidence) {
        free(ctx);
        return;
    }
    if (test_fail_allocation() ||
        c30e_cctv_sink_init(&ctx->sink, cfg.sink_capacity) != C30E_CCTV_OK) {
        free(ctx->evidence);
        free(ctx);
        return;
    }
    ctx->cfg = cfg;
    ctx->aggregate_allocation_bound = total;
    ctx->sink_allocation_bytes = sink_bytes;
    ctx->state = C30E_CCTV_CAPTURE_STATE_ELIGIBLE;
    ctx->status = C30E_CCTV_CAPTURE_OK;
    ctx->quality_status = C30E_CCTV_CAPTURE_OK;
    ctx->identity_cursor = 1;
    ctx->scope.version = 1;
    ctx->scope.declared_profile = 1;
    ctx->scope.intentional_exclusions =
        C30E_CAPTURE_EXCLUDE_VERIFY | C30E_CAPTURE_EXCLUDE_SPECULATIVE |
        C30E_CAPTURE_EXCLUDE_ROLLBACK | C30E_CAPTURE_EXCLUDE_ACCELERATED |
        C30E_CAPTURE_EXCLUDE_UNSUPPORTED_TOPOLOGY;
    ctx->scope.declared_forward_limit = 2;
#ifdef C30E_CCTV_CAPTURE_TEST
    if (g_test_identity_cursor != 0) {
        ctx->identity_cursor = g_test_identity_cursor;
        g_test_identity_cursor = 0;
    }
#endif
    ctx->producer_id = UINT32_MAX;
    *out = ctx;
#endif
}

static bool is_disabled(const c30e_cctv_capture *ctx) {
    return !ctx || ctx == &g_disabled_context ||
           ctx->state == C30E_CCTV_CAPTURE_STATE_DISABLED;
}

#if C30E_CCTV_COMPILE_ENABLED
static c30e_cctv_capture_status finish_envelope(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle handle, bool aborting);

static bool is_owner_thread(const c30e_cctv_capture *ctx) {
    return !ctx->owner_set || pthread_equal(ctx->owner, pthread_self()) != 0;
}
#endif

c30e_cctv_capture_status c30e_cctv_capture_get_status(
    const c30e_cctv_capture *ctx) {
    return ctx ? ctx->status : C30E_CCTV_CAPTURE_INVALID_STATE;
}

uint32_t c30e_cctv_capture_get_cleanup_error_mask(
    const c30e_cctv_capture *ctx) {
    return ctx ? ctx->cleanup_error_mask : 0u;
}

c30e_cctv_capture_state c30e_cctv_capture_get_state(
    const c30e_cctv_capture *ctx) {
    return ctx ? ctx->state : C30E_CCTV_CAPTURE_STATE_FAILED;
}

const c30e_cctv_capture_identity *c30e_cctv_capture_get_identity(
    const c30e_cctv_capture *ctx) {
    return ctx && !is_disabled(ctx) ? &ctx->identity : NULL;
}

c30e_cctv_capture_status c30e_cctv_capture_get_forward_identity(
    const c30e_cctv_capture *ctx, uint32_t forward_index,
    uint32_t *out_forward_id) {
    if (!ctx || !out_forward_id)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    /* Only admitted forwards are readable; the identity is copied from the
     * adapter's bounded scope metadata, never from mutable context or
     * recorder storage. */
    if (forward_index >= ctx->scope.selected_forward_count)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    *out_forward_id = ctx->scope.selected_forward_ids[forward_index];
    return C30E_CCTV_CAPTURE_OK;
}

int c30e_cctv_capture_is_compile_enabled(void) {
    return C30E_CCTV_COMPILE_ENABLED ? 1 : 0;
}

int c30e_cctv_capture_is_runtime_enabled(void) {
#if C30E_CCTV_COMPILE_ENABLED
    return c30e_cctv_get_tier() != C30E_CCTV_TIER_OFF;
#else
    return 0;
#endif
}

uint64_t c30e_cctv_capture_usable_ring_capacity(uint32_t ring_capacity) {
    return ring_capacity > 1u ? (uint64_t)ring_capacity - 1u : 0u;
}

#if C30E_CCTV_COMPILE_ENABLED
static bool test_should_fail(uint32_t operation) {
#ifdef C30E_CCTV_CAPTURE_TEST
    if ((g_test_fail_operations & operation) != 0) {
        g_test_fail_operations &= ~operation;
        return true;
    }
#else
    (void)operation;
#endif
    return false;
}

static void set_failure(c30e_cctv_capture *ctx,
                        c30e_cctv_capture_status status) {
    if (ctx->status == C30E_CCTV_CAPTURE_OK ||
        ctx->status == C30E_CCTV_CAPTURE_EMISSION_LOSS ||
        ctx->status == C30E_CCTV_CAPTURE_OVERFLOW ||
        ctx->status == C30E_CCTV_CAPTURE_COLLECTION_FAILURE ||
        ctx->status == C30E_CCTV_CAPTURE_ABANDONED)
        ctx->status = status;
}

static void set_quality(c30e_cctv_capture *ctx,
                        c30e_cctv_capture_status status) {
    if (ctx->quality_status == C30E_CCTV_CAPTURE_OK ||
        status == C30E_CCTV_CAPTURE_ABANDONED)
        ctx->quality_status = status;
    if (ctx->status == C30E_CCTV_CAPTURE_OK)
        ctx->status = status;
}

static bool cleanup_call_allowed(c30e_cctv_capture *ctx, size_t index) {
    if (ctx->cleanup_attempts[index] >= CLEANUP_ATTEMPT_LIMIT) return false;
    ctx->cleanup_attempts[index]++;
    return true;
}

static void cleanup_failure(c30e_cctv_capture *ctx, uint32_t bit) {
    ctx->cleanup_error_mask |= bit;
    set_failure(ctx, C30E_CCTV_CAPTURE_FINALIZE_FAILED);
}

/*
 * Cleanup is single-thread-owned, dependency-ordered, and bounded to two
 * explicit attempts per operation (the initial attempt plus one caller retry).
 * A downstream step is reached only after its predecessor has succeeded, or
 * when that predecessor is not applicable. Collector ownership is retained
 * while a retirement/discard obligation still requires it: the unchanged
 * recorder cannot discard pending records or shut down once unbound, so a
 * premature unbind permanently removes the only recovery path. A blocked step
 * consumes no attempt and records no downstream failure; a later successful
 * retry never clears a historical failure bit.
 */
static bool cleanup_owned(c30e_cctv_capture *ctx) {
    if (!ctx->recorder_owned) return true;
    if (!is_owner_thread(ctx)) {
        set_failure(ctx, C30E_CCTV_CAPTURE_WRONG_THREAD);
        return false;
    }

    bool retire_required = ctx->producer_registered != 0;
    bool discard_required = ctx->producer_registered != 0 &&
                            ctx->collector_bound != 0;

    if (retire_required && !ctx->producer_retired) {
        if (cleanup_call_allowed(ctx, 0)) {
            int rc = test_should_fail(CAPTURE_FAIL_RETIRE)
                         ? C30E_CCTV_BUSY
                         : c30e_cctv_producer_retire(ctx->producer_id);
            if (rc == C30E_CCTV_OK) ctx->producer_retired = 1;
            else cleanup_failure(ctx, CLEANUP_RETIRE);
        } else {
            cleanup_failure(ctx, CLEANUP_RETIRE);
        }
    }

    bool retire_ok = !retire_required || ctx->producer_retired != 0;

    if (discard_required && retire_ok && !ctx->discarded_events) {
        if (!c30e_cctv_collector_is_owner()) {
            cleanup_failure(ctx, CLEANUP_DISCARD);
        } else if (cleanup_call_allowed(ctx, 1)) {
            int rc = test_should_fail(CAPTURE_FAIL_DISCARD)
                         ? C30E_CCTV_BUSY
                         : c30e_cctv_ring_discard_pending(ctx->producer_id);
            if (rc == C30E_CCTV_OK) ctx->discarded_events = 1;
            else cleanup_failure(ctx, CLEANUP_DISCARD);
        } else {
            cleanup_failure(ctx, CLEANUP_DISCARD);
        }
    }

    bool discard_ok = !discard_required || ctx->discarded_events != 0;

    if (ctx->collector_bound && !ctx->collector_unbound && retire_ok &&
        discard_ok && c30e_cctv_collector_is_owner()) {
        if (cleanup_call_allowed(ctx, 2)) {
            int rc = test_should_fail(CAPTURE_FAIL_UNBIND)
                         ? C30E_CCTV_BUSY : c30e_cctv_collector_unbind();
            if (rc == C30E_CCTV_OK) ctx->collector_unbound = 1;
            else cleanup_failure(ctx, CLEANUP_UNBIND);
        } else {
            cleanup_failure(ctx, CLEANUP_UNBIND);
        }
    }

    bool unbind_ok = !ctx->collector_bound || ctx->collector_unbound != 0;

    if (ctx->recorder_owned && !ctx->recorder_shutdown && retire_ok &&
        discard_ok && unbind_ok) {
        if (cleanup_call_allowed(ctx, 3)) {
            int rc = test_should_fail(CAPTURE_FAIL_SHUTDOWN)
                         ? C30E_CCTV_BUSY : c30e_cctv_shutdown();
            if (rc == C30E_CCTV_OK) {
                ctx->recorder_shutdown = 1;
                ctx->recorder_owned = 0;
            } else {
                cleanup_failure(ctx, CLEANUP_SHUTDOWN);
            }
        } else {
            cleanup_failure(ctx, CLEANUP_SHUTDOWN);
        }
    }

    return ctx->recorder_shutdown != 0 && ctx->cleanup_error_mask == 0;
}

static c30e_cctv_capture_status assign_identity(c30e_cctv_capture *ctx) {
    uint64_t request_sequence = 0;
    uint64_t forward_id = 0;
    uint64_t task_id = 0;
    if (!next_identity(ctx, UINT64_MAX, &request_sequence) ||
        !next_identity(ctx, UINT32_MAX, &forward_id) ||
        !next_identity(ctx, UINT64_MAX, &task_id) ||
        request_sequence == 0 || forward_id == 0 || task_id == 0)
        return C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED;

    c30e_cctv_new_run_id(ctx->identity.capture_id);
    c30e_cctv_new_request_id(ctx->identity.request_id);
    ctx->identity.request_sequence = request_sequence;
    ctx->identity.forward_id = (uint32_t)forward_id;
    ctx->identity.task_id = task_id;
    return C30E_CCTV_CAPTURE_OK;
}

static bool final_snapshot(c30e_cctv_capture *ctx) {
    if (!ctx->recorder_shutdown) return false;
    /*
     * Authority is the documented exclusive-lifecycle contract plus an actual
     * successful shutdown, not a comparison of two local copies of a manifest
     * that were already identical. Read the recorder's own post-shutdown
     * manifest and bind the bundle to the exact run observed at begin. This is
     * run binding, not a fabricated independent provenance expectation.
     */
    c30e_cctv_run_manifest post;
    memset(&post, 0, sizeof(post));
    if (c30e_cctv_get_manifest(&post) != C30E_CCTV_OK ||
        post.schema_version != C30E_CCTV_SCHEMA_VERSION ||
        memcmp(post.run_id, ctx->manifest.run_id, C30E_CCTV_RUN_ID_BYTES) != 0)
        return false;
    c30e_cctv_get_final_stats(&ctx->evidence->final_stats);
    ctx->evidence->manifest = post;
    return true;
}

static c30e_cctv_capture_status finish_capture(
    c30e_cctv_capture *ctx, bool abandoned,
    c30e_cctv_evidence **out_evidence) {
    if (!ctx || !out_evidence) return C30E_CCTV_CAPTURE_INVALID_STATE;
    *out_evidence = NULL;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;

#ifdef C30E_CCTV_CAPTURE_TEST
    mark_phase(C30E_CAPTURE_PHASE_FINALIZE_ENTER);
#endif
    while (ctx->stack_size) {
        c30e_cctv_capture_handle h = {
            ctx->stack[ctx->stack_size - 1].id
        };
        (void)finish_envelope(ctx, h, true);
    }
    ctx->state = C30E_CCTV_CAPTURE_STATE_FINALIZING;
    if (!ctx->scope.scope_closed) {
        ctx->scope.scope_closed = 1;
        if (ctx->scope.disposition == C30E_CAPTURE_SCOPE_OPEN)
            ctx->scope.disposition = C30E_CAPTURE_SCOPE_CLOSED;
    }
    if (abandoned) {
        ctx->abandoned = 1;
        set_quality(ctx, C30E_CCTV_CAPTURE_ABANDONED);
    }

    if (ctx->collector_bound && !ctx->collector_unbound &&
        c30e_cctv_collector_is_owner()) {
        ctx->collect_calls++;
        if (test_should_fail(CAPTURE_FAIL_COLLECT)) {
            ctx->collection_failure = 1;
            set_quality(ctx, C30E_CCTV_CAPTURE_COLLECTION_FAILURE);
        } else {
#ifdef C30E_CCTV_CAPTURE_TEST
            mark_phase(C30E_CAPTURE_PHASE_COLLECT_START);
#endif
            (void)c30e_cctv_collect(&ctx->sink);
#ifdef C30E_CCTV_CAPTURE_TEST
            mark_phase(C30E_CAPTURE_PHASE_COLLECT_END);
#endif
        }

        c30e_cctv_stats live_stats;
        memset(&live_stats, 0, sizeof(live_stats));
        c30e_cctv_get_stats(&live_stats);
        if (live_stats.pending > 0) {
            if (ctx->sink.count == ctx->sink.capacity) {
                ctx->sink_overflow = 1;
                set_quality(ctx, C30E_CCTV_CAPTURE_OVERFLOW);
            } else {
                ctx->collection_failure = 1;
                set_quality(ctx, C30E_CCTV_CAPTURE_COLLECTION_FAILURE);
            }
        }
    } else if (ctx->collector_bound && !ctx->collector_unbound) {
        ctx->collection_failure = 1;
        set_quality(ctx, C30E_CCTV_CAPTURE_COLLECTION_FAILURE);
    }

    /* The evidence manifest is populated by final_snapshot() only after an
     * actually successful shutdown; no pre-teardown copy is authoritative. */
#ifdef C30E_CCTV_CAPTURE_TEST
    mark_phase(C30E_CAPTURE_PHASE_CLEANUP_START);
#endif
    bool cleanup_ok = cleanup_owned(ctx);
    if (!cleanup_ok || !final_snapshot(ctx)) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        set_failure(ctx, C30E_CCTV_CAPTURE_FINALIZE_FAILED);
        return C30E_CCTV_CAPTURE_FINALIZE_FAILED;
    }

    c30e_cctv_evidence *ev = ctx->evidence;
    ev->version = CAPTURE_EVIDENCE_VERSION;
    ev->quality_status = ctx->quality_status;
    ev->final_snapshot_available = 1;
    ev->abandoned = ctx->abandoned;
    ev->emission_loss = ctx->emission_loss;
    ev->collection_failure = ctx->collection_failure;
    ev->sink_overflow = ctx->sink_overflow;
    ev->discarded_events = ctx->discarded_events &&
                           ctx->evidence->final_stats.lost != 0;
    ev->cleanup_failed = ctx->cleanup_error_mask != 0;
    ev->events_drained = ctx->sink.count;
    ev->emission_attempts = ctx->emission_attempts;
    ev->emission_refusals = ctx->emission_refusals;
    ev->aggregate_allocation_bound = ctx->aggregate_allocation_bound;
    ev->recorder_allocation_limit = ctx->cfg.recorder_byte_budget;
    ev->recorder_allocated_bytes = ctx->manifest.buffer_capacity_bytes;
    ev->sink_allocation_bytes = ctx->sink_allocation_bytes;
    ev->context_allocation_bytes = sizeof(*ctx);
    ev->evidence_allocation_bytes = sizeof(*ev);
    ev->collect_calls = ctx->collect_calls;
    ev->event_count = ctx->sink.count;
    /* ev->manifest was set by final_snapshot() from the post-shutdown recorder
     * manifest with the exact begin-run binding. */
    memcpy(ev->capture_id, ctx->identity.capture_id,
           sizeof(ev->capture_id));
    memcpy(ev->snapshot_run_id, ev->manifest.run_id,
           sizeof(ev->snapshot_run_id));
    ev->request_sequence = ctx->identity.request_sequence;
    ev->forward_id = ctx->identity.forward_id;
    ev->task_id = ctx->identity.task_id;
    ev->scope = ctx->scope;
    ev->events = ctx->sink.events;
    ev->cleanup_error_mask = ctx->cleanup_error_mask;
    ctx->sink.events = NULL;
    ctx->evidence = NULL;
    ctx->state = C30E_CCTV_CAPTURE_STATE_FINALIZED;
    if (ctx->quality_status == C30E_CCTV_CAPTURE_OK)
        ctx->status = C30E_CCTV_CAPTURE_OK;
#ifdef C30E_CCTV_CAPTURE_TEST
    mark_phase(C30E_CAPTURE_PHASE_FINAL_DONE);
#endif
    *out_evidence = ev;
    return C30E_CCTV_CAPTURE_OK;
}
#endif

c30e_cctv_capture_status c30e_cctv_capture_begin(c30e_cctv_capture *ctx) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ELIGIBLE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;

#ifdef C30E_CCTV_CAPTURE_TEST
    mark_phase(C30E_CAPTURE_PHASE_BEGIN_ENTER);
#endif
    ctx->state = C30E_CCTV_CAPTURE_STATE_STARTING;
    ctx->status = C30E_CCTV_CAPTURE_OK;
    ctx->quality_status = C30E_CCTV_CAPTURE_OK;

#if C30E_CCTV_COMPILE_ENABLED
    ctx->owner = pthread_self();
    ctx->owner_set = 1;

    /* With the documented exclusive-lifecycle precondition, OFF is the only
     * admissible ownership starting point. This check is not a lock or token. */
    if (c30e_cctv_get_tier() != C30E_CCTV_TIER_OFF) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_OWNERSHIP_CONFLICT;
        ctx->quality_status = C30E_CCTV_CAPTURE_OWNERSHIP_CONFLICT;
        return ctx->status;
    }

    c30e_cctv_capture_status identity_status = assign_identity(ctx);
    if (identity_status != C30E_CCTV_CAPTURE_OK) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = identity_status;
        ctx->quality_status = identity_status;
        return identity_status;
    }

    c30e_cctv_config recorder_cfg;
    recorder_cfg.tier = ctx->cfg.runtime_tier;
    recorder_cfg.byte_budget = ctx->cfg.recorder_byte_budget;
    recorder_cfg.ring_capacity = ctx->cfg.ring_capacity;
    recorder_cfg.max_producers = 1u;
    if (test_should_fail(CAPTURE_FAIL_INIT) ||
        c30e_cctv_init(&recorder_cfg) != C30E_CCTV_OK) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_ALLOC_FAILED;
        ctx->quality_status = ctx->status;
        return ctx->status;
    }
    ctx->recorder_owned = 1;

    memset(&ctx->manifest, 0, sizeof(ctx->manifest));
    if (c30e_cctv_get_manifest(&ctx->manifest) != C30E_CCTV_OK ||
        ctx->manifest.schema_version != C30E_CCTV_SCHEMA_VERSION ||
        ctx->manifest.ring_capacity != ctx->cfg.ring_capacity ||
        ctx->manifest.registry_slots != 1u ||
        ctx->manifest.buffer_capacity_events != ctx->cfg.ring_capacity ||
        ctx->manifest.buffer_capacity_bytes > ctx->cfg.recorder_byte_budget ||
        memcmp(ctx->manifest.run_id, (uint8_t[C30E_CCTV_RUN_ID_BYTES]){0},
               C30E_CCTV_RUN_ID_BYTES) == 0) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_UNSUPPORTED;
        ctx->status = C30E_CCTV_CAPTURE_UNSUPPORTED;
        ctx->quality_status = ctx->status;
        cleanup_owned(ctx);
        return ctx->status;
    }

    int register_rc = test_should_fail(CAPTURE_FAIL_REGISTER)
                          ? C30E_CCTV_EXHAUSTED
                          : c30e_cctv_producer_register(&ctx->producer_id);
    if (register_rc != C30E_CCTV_OK) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_REGISTER_FAILED;
        ctx->quality_status = ctx->status;
        cleanup_owned(ctx);
        return ctx->status;
    }
    ctx->producer_registered = 1;

    int bind_rc = test_should_fail(CAPTURE_FAIL_BIND)
                      ? C30E_CCTV_BUSY : c30e_cctv_collector_bind();
    if (bind_rc != C30E_CCTV_OK) {
        ctx->state = C30E_CCTV_CAPTURE_STATE_FAILED;
        ctx->status = C30E_CCTV_CAPTURE_BIND_FAILED;
        ctx->quality_status = ctx->status;
        cleanup_owned(ctx);
        return ctx->status;
    }
    ctx->collector_bound = 1;
    ctx->collector_unbound = 0;
    ctx->state = C30E_CCTV_CAPTURE_STATE_ACTIVE;
#ifdef C30E_CCTV_CAPTURE_TEST
    mark_phase(C30E_CAPTURE_PHASE_BEGIN_DONE);
#endif
    return C30E_CCTV_CAPTURE_OK;
#else
    ctx->state = C30E_CCTV_CAPTURE_STATE_DISABLED;
    ctx->status = C30E_CCTV_CAPTURE_DISABLED;
    ctx->quality_status = ctx->status;
    return ctx->status;
#endif
}

#if C30E_CCTV_COMPILE_ENABLED
/*
 * Shared request-identity TASK emission (E2.3c1-A-R2 R1-F03 refactor).
 * `count_lifecycle` accounts the record against the typed-profile lifecycle
 * reservation. The test-only reserved-capacity stand-in emits the same
 * record without consuming the reservation: it is a capacity proof for the
 * fixture/performance plans, never a lifecycle record and never a C30d
 * observation.
 */
static c30e_cctv_capture_status emit_lifecycle_record(
    c30e_cctv_capture *ctx, c30e_task_state task_state,
    bool count_lifecycle) {
    if (ctx->emission_attempts != UINT64_MAX) ctx->emission_attempts++;
    c30e_cctv_event *event = c30e_cctv_reserve_event(
        ctx->producer_id, C30E_EV_TASK);
    if (!event) {
        ctx->emission_loss = 1;
        ctx->scope.unexpected_loss = 1;
        ctx->scope.observation_failure = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
        ctx->detailed_closed = 1;
        if (ctx->emission_refusals != UINT64_MAX) ctx->emission_refusals++;
        set_quality(ctx, C30E_CCTV_CAPTURE_EMISSION_LOSS);
        return C30E_CCTV_CAPTURE_EMISSION_LOSS;
    }

    memcpy(event->task.hdr.request_id, ctx->identity.request_id,
           sizeof(event->task.hdr.request_id));
    event->task.hdr.forward_id = ctx->identity.forward_id;
    event->task.hdr.task_id = ctx->identity.task_id;
    event->task.task_state = (uint8_t)task_state;
    event->task.hdr.event_size = (uint32_t)sizeof(c30e_cctv_task_event);

    int commit_rc = test_should_fail(CAPTURE_FAIL_COMMIT)
                        ? C30E_CCTV_BUSY
                        : c30e_cctv_commit_event(ctx->producer_id, event);
    if (commit_rc != C30E_CCTV_OK) {
        ctx->emission_loss = 1;
        ctx->scope.unexpected_loss = 1;
        ctx->scope.observation_failure = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
        ctx->detailed_closed = 1;
        if (ctx->emission_refusals != UINT64_MAX) ctx->emission_refusals++;
        set_quality(ctx, C30E_CCTV_CAPTURE_EMISSION_LOSS);
        return C30E_CCTV_CAPTURE_EMISSION_LOSS;
    }
    /* E2.3c1-A-R4 R3-F01: account the record against the dedicated
     * lifecycle reservation. Terminal records consume the single
     * dedicated terminal slot; every other record consumes a nonterminal
     * slot. Legacy (non-counted) stand-in emissions bypass this
     * accounting by design. */
    if (count_lifecycle) {
        if (capture_lifecycle_is_terminal(task_state)) {
            ctx->lifecycle_terminal = 1;
        } else if (ctx->lifecycle_nonterminal != UINT32_MAX) {
            ctx->lifecycle_nonterminal++;
        }
    }
    return C30E_CCTV_CAPTURE_OK;
}
#endif

c30e_cctv_capture_status c30e_cctv_capture_emit_task_state(
    c30e_cctv_capture *ctx, c30e_task_state task_state) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
#if C30E_CCTV_COMPILE_ENABLED
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    /* Rejected caller misuse: an out-of-enum value is outside the capture
     * contract, was never an expected observation and made no recorder call.
     * It must not be mislabelled as recorder-side emission loss. */
    if (task_state < C30E_TASK_CREATED ||
        task_state > C30E_TASK_GPU_DISCARDED)
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    /* A defined recorder TASK state outside this adapter's allowlisted emit
     * set is an omitted expected observation. Public status and quality are
     * degraded, but no recorder attempt/loss/refusal counter is invented for
     * an event that was never submitted. */
    if (task_state > C30E_TASK_CPU_RECOMPUTED) {
        set_quality(ctx, C30E_CCTV_CAPTURE_UNSUPPORTED);
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    }
    /* E2.3c1-A-R4 R3-F01: typed-profile lifecycle terminal reservation.
     * Once the typed computational profile is engaged (a forward has been
     * admitted), the dedicated request terminal slot is protected:
     *   - nonterminal records may consume only the two reserved
     *     nonterminal slots, so they can never consume the terminal
     *     reservation (the duplicate-BEGIN-during-computation
     *     counterexample);
     *   - the terminal record (COMPLETED/CANCELLED) is emittable exactly
     *     once; a repeated terminal attempt is refused;
     *   - after the terminal the request lifecycle is complete: any
     *     further record is refused, and forward_begin refuses further
     *     computational admission.
     * Every refusal makes no recorder call, fabricates no loss and is not
     * mislabelled as emission loss (explicit misuse classification).
     * Legacy contexts outside the typed profile (no admitted forward)
     * keep the previous unbounded behaviour. */
    if (ctx->forward_count != 0) {
        if (capture_lifecycle_is_terminal(task_state)) {
            if (ctx->lifecycle_terminal)
                return C30E_CCTV_CAPTURE_UNSUPPORTED;
        } else if (ctx->lifecycle_terminal ||
                   ctx->lifecycle_nonterminal >=
                       LIFECYCLE_NONTERMINAL_RESERVATION) {
            return C30E_CCTV_CAPTURE_UNSUPPORTED;
        }
    }
    return emit_lifecycle_record(ctx, task_state, true);
#else
    (void)task_state;
    return C30E_CCTV_CAPTURE_DISABLED;
#endif
}

#if C30E_CCTV_COMPILE_ENABLED
static bool capture_now(uint64_t *out) {
#ifdef C30E_CCTV_CAPTURE_TEST
    if (g_test_force_clock_enabled) {
        if (!out) return false;
        *out = g_test_force_clock_ns;
        return true;
    }
    if (g_test_fail_clock) return false;
#endif
    struct timespec ts;
    if (!out || clock_gettime(CLOCK_MONOTONIC, &ts) != 0 ||
        ts.tv_sec < 0 || ts.tv_nsec < 0 || ts.tv_nsec >= 1000000000L ||
        (uint64_t)ts.tv_sec > (UINT64_MAX - (uint64_t)ts.tv_nsec) /
                                 1000000000ULL)
        return false;
    *out = (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
    return true;
}

static c30e_cctv_capture_status emit_envelope_event(
    c30e_cctv_capture *ctx, capture_frame *f, c30e_task_state state,
    uint64_t elapsed) {
    if (ctx->compute_events >= COMPUTE_TASK_LIMIT)
        return C30E_CCTV_CAPTURE_OVERFLOW;
    if (ctx->emission_attempts != UINT64_MAX) ctx->emission_attempts++;
    c30e_cctv_event *event =
        c30e_cctv_reserve_event(ctx->producer_id, C30E_EV_TASK);
    if (!event) {
        ctx->emission_loss = 1;
        ctx->scope.unexpected_loss = 1;
        ctx->scope.observation_failure = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
        ctx->detailed_closed = 1;
        if (ctx->emission_refusals != UINT64_MAX) ctx->emission_refusals++;
        set_quality(ctx, C30E_CCTV_CAPTURE_EMISSION_LOSS);
        return C30E_CCTV_CAPTURE_EMISSION_LOSS;
    }
    memcpy(event->task.hdr.request_id, ctx->identity.request_id,
           sizeof(event->task.hdr.request_id));
    event->task.hdr.forward_id = f->forward;
    event->task.hdr.task_id = f->id;
    event->task.hdr.parent_task_id = f->parent;
    event->task.hdr.layer = f->layer;
    event->task.hdr.phase = f->phase;
    event->task.task_state = (uint8_t)state;
    event->task.work_rows = f->rows;
    event->task.elapsed_ns = elapsed;
    static const char *const operation_names[] = {
        "", "forward", "layer", "attention", "deltanet", "moe"
    };
    if (f->kind <= C30E_CAPTURE_MOE)
        memcpy(event->task.source_symbol, operation_names[f->kind],
               strlen(operation_names[f->kind]));
    event->task.hdr.event_size = (uint32_t)sizeof(c30e_cctv_task_event);
    int commit_rc = test_should_fail(CAPTURE_FAIL_COMMIT)
                        ? C30E_CCTV_BUSY
                        : c30e_cctv_commit_event(ctx->producer_id, event);
    if (commit_rc != C30E_CCTV_OK) {
        ctx->emission_loss = 1;
        ctx->scope.unexpected_loss = 1;
        ctx->scope.observation_failure = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
        ctx->detailed_closed = 1;
        if (ctx->emission_refusals != UINT64_MAX) ctx->emission_refusals++;
        set_quality(ctx, C30E_CCTV_CAPTURE_EMISSION_LOSS);
        return C30E_CCTV_CAPTURE_EMISSION_LOSS;
    }
    ctx->compute_events++;
    if (f->kind != C30E_CAPTURE_FORWARD) ctx->forward_events++;
    return C30E_CCTV_CAPTURE_OK;
}

static c30e_cctv_capture_status begin_envelope(
    c30e_cctv_capture *ctx, uint64_t parent, uint32_t forward,
    uint32_t layer, uint8_t phase, uint64_t rows,
    c30e_cctv_capture_kind kind,
    c30e_cctv_capture_handle *out) {
    uint64_t task_id = 0;
    if (!out || ctx->stack_size >= COMPUTE_STACK_LIMIT ||
        !next_identity(ctx, UINT64_MAX, &task_id)) {
        /* Genuine identity exhaustion (valid output, stack capacity present)
         * is an unexpected observation failure: the expected record was never
         * emitted and no open envelope is stranded by the refusal. */
        if (out && ctx->stack_size < COMPUTE_STACK_LIMIT)
            ctx->scope.observation_failure = 1;
        return C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED;
    }
    uint64_t now = 0;
    bool timed = capture_now(&now);
    if (!timed) {
        ctx->scope.timing_unavailable = 1;
        ctx->scope.observation_failure = 1;
    }
    capture_frame f = {
        .id = task_id, .parent = parent,
        .rows = rows,
        .started = now, .forward = forward, .layer = layer,
        .kind = (uint8_t)kind, .phase = phase
    };
    c30e_cctv_capture_status rc = emit_envelope_event(ctx, &f, C30E_TASK_BEGIN, 0);
    if (rc != C30E_CCTV_CAPTURE_OK) {
        ctx->scope.observation_failure = 1;
        return rc;
    }
    ctx->stack[ctx->stack_size++] = f;
    out->token = f.id;
    ctx->stack[ctx->stack_size - 1].started = timed ? now : UINT64_MAX;
    return C30E_CCTV_CAPTURE_OK;
}

/* ---------------------------------------------------------------------------
 * E2.3c1-M0: additive synchronous GPU command observation sub-scope.
 * Every function here requires the explicit opt-in admission
 * (c30e_cctv_capture_gpu_profile_admit); a context that never admits keeps
 * the accepted CPU-only behaviour, and nothing in this block alters an
 * accepted CPU constructor, status, lifecycle accounting or evidence
 * semantic. GPU scope closure lives only in bounded external metadata
 * (get_gpu_scope): no closure event is invented and no existing event
 * family is repurposed. Command facts use CCTV-native enum domains; the
 * caller translates backend-private (E1) enums through an explicit
 * table and never assumes numeric equality across the two ABIs.
 * ------------------------------------------------------------------------ */

static void gpu_loss(c30e_cctv_capture *ctx) {
    ctx->emission_loss = 1;
    ctx->scope.unexpected_loss = 1;
    ctx->scope.observation_failure = 1;
    ctx->scope.scope_closed = 1;
    ctx->scope.disposition = C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
    ctx->detailed_closed = 1;
    if (ctx->emission_refusals != UINT64_MAX) ctx->emission_refusals++;
    ctx->gpu_observation_failure = 1;
    if (ctx->forward_count >= 1 && ctx->forward_count <= 2) {
        ctx->gpu_closure[ctx->forward_count - 1] =
            C30E_GPU_CLOSURE_OBSERVATION_FAILURE;
        /* E2.3c1-M0R2 (obligation 2): admission records the failure
         * reason explicitly and distinguishably (the first authoritative
         * reason wins). */
        if (ctx->gpu_admission_closed[ctx->forward_count - 1] ==
            C30E_GPU_ADMISSION_OPEN)
            ctx->gpu_admission_closed[ctx->forward_count - 1] =
                C30E_GPU_ADMISSION_OBSERVATION_FAILURE;
    }
    set_quality(ctx, C30E_CCTV_CAPTURE_EMISSION_LOSS);
}

static c30e_cctv_capture_status gpu_emit_event(
    c30e_cctv_capture *ctx, gpu_command_slot *s, uint8_t gpu_state,
    uint64_t boundary_ns) {
    const c30e_cctv_gpu_command_facts *f = &s->facts;
    if (ctx->gpu_events >= C30E_GPU_EVENTS_MAX)
        return C30E_CCTV_CAPTURE_OVERFLOW;
    if (ctx->emission_attempts != UINT64_MAX) ctx->emission_attempts++;
    c30e_cctv_event *event =
        c30e_cctv_reserve_event(ctx->producer_id, C30E_EV_GPU);
    if (!event) { gpu_loss(ctx); return C30E_CCTV_CAPTURE_EMISSION_LOSS; }
    memcpy(event->gpu.hdr.request_id, ctx->identity.request_id,
           sizeof(event->gpu.hdr.request_id));
    event->gpu.hdr.forward_id = s->forward_id;
    event->gpu.hdr.task_id = s->task_id;
    event->gpu.hdr.parent_task_id = s->parent_task;
    event->gpu.hdr.layer = f->layer;
    event->gpu.hdr.phase = s->phase;
    event->gpu.gpu_state = gpu_state;
    event->gpu.device_id = ctx->gpu_device_id;
    event->gpu.queue_id = ctx->gpu_queue_id;
    event->gpu.command_id = s->command_id;
    /* One synchronous command = one command buffer and one encoder; the
     * dispatch identity is command-level (per-dispatch granularity is
     * capacity-rejected and declared in the sub-scope metadata). */
    event->gpu.encoder_id = s->command_id;
    event->gpu.dispatch_id = 1u;
    static const char *const gpu_labels[4] = {
        "", "iq2_xxs_gemv", "iq2_xxs_gemm", "iq2_xxs_multi"};
    if (f->kind >= 1u && f->kind <= 3u)
        memcpy(event->gpu.pipeline_label, gpu_labels[f->kind],
               strlen(gpu_labels[f->kind]));
    event->gpu.pipeline_hash = 0;   /* explicitly unavailable */
    event->gpu.grid_x = f->grid_x;
    event->gpu.grid_y = f->grid_y;
    event->gpu.grid_z = f->grid_z;
    event->gpu.threadgroup_x = f->threadgroup_x;
    event->gpu.threadgroup_y = f->threadgroup_y;
    event->gpu.threadgroup_z = f->threadgroup_z;
    /* Each record carries its own observed stage timestamp; other stage
     * fields are zero (explicitly unavailable). The device execution
     * interval and SCHEDULED remain unavailable (contract §0.5): the
     * recorder reservation timestamp stays in the header, distinct from
     * these actual observation timestamps. */
    event->gpu.host_encode_ns =
        gpu_state == C30E_GPU_ENCODE ? f->host_encode_ns : 0;
    event->gpu.host_commit_ns =
        gpu_state == C30E_GPU_COMMIT ? f->host_commit_ns : 0;
    event->gpu.host_completed_ns =
        (gpu_state == C30E_GPU_COMPLETED || gpu_state == C30E_GPU_ERROR)
            ? f->host_completed_ns : 0;
    /* The schema has no discard-boundary field: the DISCARDED record
     * carries host_consumed_ns = 0 (unavailable) rather than overloading
     * the consumption field. */
    event->gpu.host_consumed_ns =
        gpu_state == C30E_GPU_CONSUMED ? boundary_ns : 0;
    event->gpu.host_scheduled_ns = 0;
    event->gpu.gpu_start_ns = 0;
    event->gpu.gpu_end_ns = 0;
    event->gpu.gpu_time_valid = 0;
    event->gpu.clock_error_ns = 0;
    event->gpu.refusal_reason =
        gpu_state == C30E_GPU_REFUSED ? f->refusal : C30E_GPU_REFUSAL_NONE;
    event->gpu.covered_units = f->covered_units;
    event->gpu.hdr.event_size = (uint32_t)sizeof(c30e_cctv_gpu_event);
    int commit_rc = test_should_fail(CAPTURE_FAIL_COMMIT)
                        ? C30E_CCTV_BUSY
                        : c30e_cctv_commit_event(ctx->producer_id, event);
    if (commit_rc != C30E_CCTV_OK) {
        gpu_loss(ctx);
        return C30E_CCTV_CAPTURE_EMISSION_LOSS;
    }
    ctx->gpu_events++;
    return C30E_CCTV_CAPTURE_OK;
}

/* E2.3c1-M0R2 (obligation 4): exact complete-identity token comparison.
 * The settlement token carries the FULL adapter-owned capture/request
 * identity plus the run-local command identity; settlement compares the
 * complete identity exactly. There is no hashed compression and therefore
 * no hash-induced aliasing: distinct assigned identities can never share
 * a token. (No mathematical collision-freedom claim is made for the
 * generated UUID identities themselves — exact matching of distinct
 * assigned identities is the requirement.) The accepted CPU handle ABI is
 * untouched; footage task identities are unchanged. */
static bool gpu_token_identity_equal(const c30e_cctv_gpu_token *a,
                                     const c30e_cctv_gpu_token *b) {
    return memcmp(a->capture_id, b->capture_id, sizeof(a->capture_id)) == 0 &&
           memcmp(a->request_id, b->request_id, sizeof(a->request_id)) == 0 &&
           a->command_id == b->command_id;
}

/* A real token always carries a nonzero run-local command identity; the
 * all-zero token (and any token without one) names no obligation. */
static bool gpu_token_is_null(const c30e_cctv_gpu_token *t) {
    return !t || t->command_id == 0;
}

/* Fill a token from the owning capture's adapter-owned identity and the
 * run-local command identity (full identity; never a hash, never a raw
 * pointer, no global state, no new synchronization). */
static void gpu_token_fill(c30e_cctv_gpu_token *out,
                           const c30e_cctv_capture_identity *id,
                           uint32_t command_id) {
    memset(out, 0, sizeof(*out));
    memcpy(out->capture_id, id->capture_id, sizeof(out->capture_id));
    memcpy(out->request_id, id->request_id, sizeof(out->request_id));
    out->command_id = command_id;
}

/* E2.3c1-M0R (M0-F04): authoritative per-forward settlement closure,
 * separate from admission closure. Priority: a sticky observation failure
 * (set by the loss path and the identity-exhaustion path, never
 * recomputed over) > INCOMPLETE (any unresolved or incompletely observed
 * command) > OPEN (admission still open or legitimate pending
 * settlements) > MIXED (fully reconciled with an explicitly unavailable
 * command-level disposition) > COMPLETE (closed admission, every command
 * accounted for with a complete observation). An incomplete, mixed or
 * unresolved observation is never represented as fully reconciled or
 * completely observed. Slot scanning is bounded by the forward's admitted
 * command count — no per-slot allocation, no synchronization. */
static void gpu_closure_recompute(c30e_cctv_capture *ctx) {
    for (unsigned fi = 0; fi < 2 && fi < ctx->forward_count; fi++) {
        if (ctx->gpu_closure[fi] == C30E_GPU_CLOSURE_OBSERVATION_FAILURE)
            continue;   /* authoritative; never overwritten */
        int has_pending = 0, has_unresolved = 0, has_incomplete = 0,
            has_mixed = 0, has_entry = 0;
        unsigned begin_i = fi * C30E_GPU_CAP_MAX;
        unsigned end_i = begin_i + ctx->gpu_forward_commands[fi];
        if (end_i > GPU_COMMAND_SLOTS) end_i = GPU_COMMAND_SLOTS;
        for (unsigned i = begin_i; i < end_i; i++) {
            gpu_command_slot *s = &ctx->gpu_commands[i];
            has_entry = 1;
            if (s->state == GPU_CMD_PENDING) has_pending = 1;
            if (s->state == GPU_CMD_UNRESOLVED) has_unresolved = 1;
            if (s->state == GPU_CMD_SETTLED_UNAVAILABLE) has_mixed = 1;
            if (s->observation_incomplete) has_incomplete = 1;
        }
        if (!has_entry) {
            /* E2.3c1-M0R2 (obligation 2): an empty forward with closed
             * admission explicitly records NO_COMMANDS — no observed
             * commands, without claiming observation completeness and
             * without fabricating events. While admission is open the
             * scope stays OPEN (commands may still arrive). */
            if (ctx->gpu_admission_closed[fi] != C30E_GPU_ADMISSION_OPEN)
                ctx->gpu_closure[fi] = C30E_GPU_CLOSURE_NO_COMMANDS;
            continue;
        }
        if (has_unresolved || has_incomplete) {
            ctx->gpu_closure[fi] = C30E_GPU_CLOSURE_INCOMPLETE;
        } else if (has_pending ||
                   ctx->gpu_admission_closed[fi] == C30E_GPU_ADMISSION_OPEN) {
            /* Admission closure never blocks legitimate settlement, and
             * settlement closure never claims completion while admission
             * remains open or units are still pending (§0.3). */
            ctx->gpu_closure[fi] = C30E_GPU_CLOSURE_OPEN;
        } else if (has_mixed) {
            ctx->gpu_closure[fi] = C30E_GPU_CLOSURE_MIXED;
        } else {
            ctx->gpu_closure[fi] = C30E_GPU_CLOSURE_COMPLETE;
        }
    }
}

static void gpu_reconcile_orphans(c30e_cctv_capture *ctx) {
    for (unsigned i = 0; i < GPU_COMMAND_SLOTS; i++) {
        gpu_command_slot *s = &ctx->gpu_commands[i];
        if (s->state != GPU_CMD_PENDING || gpu_token_is_null(&s->token)) continue;
        int parent_open = 0;
        for (unsigned k = 0; k < ctx->stack_size; k++)
            if (ctx->stack[k].id == s->parent_task) { parent_open = 1; break; }
        if (!parent_open) {
            /* Honest incomplete metadata — never fabricate consumption or
             * discard for a command whose parent closed (§0.3). */
            s->state = GPU_CMD_UNRESOLVED;
            ctx->gpu_unresolved++;
        }
    }
    gpu_closure_recompute(ctx);
}

/* E2.3c1-M0R (M0-F01): the complete command-fact validation matrix,
 * mirroring the accepted E1 v2 observation model (e1_iq2_op_v2_observe)
 * with CCTV-native domains and the additive M0 geometry/timestamp
 * extensions. `injected_entry` selects the sole permitted carrier of the
 * fixture-only injection domain: the production entry (false) rejects
 * every injected fact; the build-gated test entry (true) requires the
 * exact injected combination (submission SUBMITTED, observed COMPLETED,
 * effective ERROR, injection flag set, publication not PUBLISHED).
 * Every check runs before any identity allocation, slot write or
 * emission, so a refused fact set never produces footage. */
static bool gpu_validate_command_facts(const c30e_cctv_gpu_command_facts *f,
                                       bool injected_entry) {
    /* Domain bounds. */
    if (f->kind < C30E_GPU_COMMAND_GEMV || f->kind > C30E_GPU_COMMAND_MULTI ||
        f->submission > C30E_GPU_SUBMISSION_SUBMITTED ||
        f->observed_terminal > C30E_GPU_TERMINAL_OTHER ||
        f->effective_terminal > C30E_GPU_TERMINAL_OTHER ||
        f->publication > C30E_GPU_PUBLICATION_NOT_PUBLISHED ||
        f->refusal > C30E_GPU_REFUSAL_TEST_INJECTED ||
        f->injected > 1 || f->encoded > 1 ||
        f->layer >= C30E_CAPTURE_TOPOLOGY_LAYERS ||
        !f->dispatch_count || f->dispatch_count > 512u)
        return false;
    /* E2.3c1-M0R2 (obligation 3): fixture-only outcome isolation. The
     * test-injected refusal reason is a fixture-only outcome marker and
     * is rejected through every entry point (production and test); the
     * production refusal taxonomy is the remaining allowlisted domain. */
    if (f->refusal == C30E_GPU_REFUSAL_TEST_INJECTED)
        return false;
    /* Injection domain. */
    if (injected_entry) {
        if (f->injected != 1 ||
            f->submission != C30E_GPU_SUBMISSION_SUBMITTED ||
            f->observed_terminal != C30E_GPU_TERMINAL_COMPLETED ||
            f->effective_terminal != C30E_GPU_TERMINAL_ERROR ||
            f->publication == C30E_GPU_PUBLICATION_PUBLISHED)
            return false;
    } else if (f->injected) {
        return false;   /* production injection facts are refused */
    }
    /* Refusal trichotomy: a refusal reason exists exactly for a
     * not-submitted command; submission-unknown asserts no refusal. */
    if (f->submission == C30E_GPU_SUBMISSION_NOT_SUBMITTED) {
        if (f->refusal == C30E_GPU_REFUSAL_NONE) return false;
    } else if (f->refusal != C30E_GPU_REFUSAL_NONE) {
        return false;
    }
    /* Command-kind dispatch multiplicity: GEMV/GEMM are single-dispatch
     * commands; only MULTI carries an output-slice count. */
    if ((f->kind == C30E_GPU_COMMAND_GEMV ||
         f->kind == C30E_GPU_COMMAND_GEMM) && f->dispatch_count != 1u)
        return false;
    if (f->submission == C30E_GPU_SUBMISSION_NOT_SUBMITTED) {
        /* A refused command has no terminal, no encode, no covered units
         * and no stage timestamps; publication is at most not-published. */
        if (f->observed_terminal != C30E_GPU_TERMINAL_UNKNOWN ||
            f->effective_terminal != C30E_GPU_TERMINAL_UNKNOWN ||
            f->publication == C30E_GPU_PUBLICATION_PUBLISHED ||
            f->encoded || f->covered_units ||
            f->host_encode_ns || f->host_commit_ns || f->host_completed_ns)
            return false;
    } else if (f->submission == C30E_GPU_SUBMISSION_UNKNOWN) {
        /* Explicitly incomplete: the covered units are known; nothing
         * else may be asserted, and nothing may be emitted. */
        if (f->observed_terminal != C30E_GPU_TERMINAL_UNKNOWN ||
            f->effective_terminal != C30E_GPU_TERMINAL_UNKNOWN ||
            f->publication != C30E_GPU_PUBLICATION_UNKNOWN ||
            f->encoded || !f->covered_units ||
            f->host_encode_ns || f->host_commit_ns || f->host_completed_ns)
            return false;
    } else {
        /* SUBMITTED: the command covered real work units. */
        if (!f->covered_units) return false;
        /* Contradictory observed/effective terminals are refused — except
         * for the fixture-only injection combination already validated
         * above (observed COMPLETED + effective ERROR carrying the
         * injection flag), which is the accepted E1 v2 injected domain.
         * An unknown side stays explicitly incomplete and is never
         * resolved from the other side (no DIRECT observed completion or
         * error is derived from a contradictory effective terminal). */
        if (!f->injected && f->observed_terminal && f->effective_terminal &&
            f->observed_terminal != f->effective_terminal)
            return false;
        /* Publication asserts a completed, publishable outcome. */
        if (f->publication == C30E_GPU_PUBLICATION_PUBLISHED &&
            (f->observed_terminal != C30E_GPU_TERMINAL_COMPLETED ||
             f->effective_terminal != C30E_GPU_TERMINAL_COMPLETED))
            return false;
    }
    /* Bounded dispatch geometry: a submitted dispatch has no zero-sized
     * axis. A refused or unknown-submission command never dispatched; its
     * geometry fields stay explicitly unavailable. */
    if (f->submission == C30E_GPU_SUBMISSION_SUBMITTED &&
        (!f->grid_x || !f->grid_y || !f->grid_z ||
         !f->threadgroup_x || !f->threadgroup_y || !f->threadgroup_z))
        return false;
    /* Timestamp consistency: a stage timestamp exists only for a stage
     * that can honestly have occurred, in checked monotonic order. Zero
     * remains explicitly unavailable (never a zero duration). */
    if (f->host_encode_ns &&
        (!f->encoded || f->submission != C30E_GPU_SUBMISSION_SUBMITTED))
        return false;
    if (f->host_commit_ns &&
        f->submission != C30E_GPU_SUBMISSION_SUBMITTED)
        return false;
    if (f->host_completed_ns &&
        (f->submission != C30E_GPU_SUBMISSION_SUBMITTED ||
         (f->observed_terminal != C30E_GPU_TERMINAL_COMPLETED &&
          f->observed_terminal != C30E_GPU_TERMINAL_ERROR)))
        return false;
    if (f->host_encode_ns && f->host_commit_ns &&
        f->host_encode_ns > f->host_commit_ns)
        return false;
    if (f->host_commit_ns && f->host_completed_ns &&
        f->host_commit_ns > f->host_completed_ns)
        return false;
    if (f->host_encode_ns && f->host_completed_ns &&
        f->host_encode_ns > f->host_completed_ns)
        return false;
    return true;
}

/* Complete the reconciliation of one published command; called only when
 * every published output unit is reconciled. E2.3c1-M0R3: command-level
 * settlement requires EXACT conservation — the reconciled total must equal
 * the published total exactly, never merely reach or exceed it; the guard
 * is unreachable under the exact per-interface rules and makes the
 * conservation requirement explicit. A mixed reconciliation marks the
 * command-level disposition explicitly unavailable (no event; the frozen
 * validator's TERMINAL_EXCL prohibition is never violated); a homogeneous
 * reconciliation emits the single command-level settlement fact at the
 * actual caller boundary. */
static c30e_cctv_capture_status gpu_settle_finalize(
    c30e_cctv_capture *ctx, gpu_command_slot *s) {
    if (s->consumed_units + s->discarded_units != s->published_units) {
        /* Exact conservation violation: never settle by reaching or
         * exceeding the published total; no state change, no emission. */
        ctx->gpu_settlement_refusals++;
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    }
    if (s->consumed_units && s->discarded_units) {
        s->state = GPU_CMD_SETTLED_UNAVAILABLE;
        ctx->gpu_mixed++;
        gpu_closure_recompute(ctx);
        return C30E_CCTV_CAPTURE_OK;
    }
    uint64_t now = 0;
    bool timed = capture_now(&now);
    if (!timed) {
        ctx->scope.timing_unavailable = 1;
        ctx->scope.observation_failure = 1;
    }
    uint8_t settle_state = s->consumed_units ? C30E_GPU_CONSUMED
                                             : C30E_GPU_DISCARDED;
    c30e_cctv_capture_status rc = gpu_emit_event(
        ctx, s, settle_state, timed ? now : 0);
    if (rc != C30E_CCTV_CAPTURE_OK) {
        memset(&s->token, 0, sizeof(s->token));
        s->state = GPU_CMD_UNRESOLVED;
        ctx->gpu_unresolved++;
        return rc;
    }
    s->state = settle_state == C30E_GPU_CONSUMED
                   ? GPU_CMD_SETTLED_CONSUMED : GPU_CMD_SETTLED_DISCARDED;
    ctx->gpu_settled++;
    gpu_closure_recompute(ctx);
    return C30E_CCTV_CAPTURE_OK;
}

c30e_cctv_capture_status c30e_cctv_capture_gpu_profile_admit(
    c30e_cctv_capture *ctx, uint32_t cap_per_forward,
    uint32_t device_id, uint32_t queue_id) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    if (ctx->gpu_admitted) return C30E_CCTV_CAPTURE_UNSUPPORTED;
    if (cap_per_forward == 0 || cap_per_forward > C30E_GPU_CAP_MAX ||
        !device_id || !queue_id)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (ctx->detailed_closed || ctx->lifecycle_terminal)
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    /* E2.3c1-M0R (M0-F05): verify the ACTUAL ring, sink and resource
     * configuration against the authorized 805 + 160 = 965-event
     * allocation before any GPU admission or emission: the approved
     * 1,024-physical / 1,023-usable ring (965 planned, 58 unallocated,
     * dedicated terminal reservations preserved — a smaller or otherwise
     * non-approved ring cannot carry the authorized plan), a sink able to
     * drain the full planned allocation, the planned event bytes within
     * the recorder's authorized budget and the preserved 64 MiB aggregate
     * ceiling. A refusal creates no GPU admission state, makes no
     * recorder call and fabricates no loss; the accepted CPU-only
     * behaviour is untouched (this check exists only inside GPU
     * profile admission). */
    if (ctx->cfg.ring_capacity != 1024u ||
        ctx->cfg.sink_capacity < 965u ||
        965ull * (uint64_t)sizeof(c30e_cctv_event) >
            ctx->cfg.recorder_byte_budget ||
        ctx->aggregate_allocation_bound >
            C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    ctx->gpu_admitted = 1;
    ctx->gpu_cap = (uint8_t)cap_per_forward;
    ctx->gpu_device_id = device_id;
    ctx->gpu_queue_id = queue_id;
    return C30E_CCTV_CAPTURE_OK;
}

/* Shared command-result core. `injected_entry` selects the production
 * entry (false: every injected fact refused) from the build-gated test
 * entry (true: the exact fixture-only injection combination only). */
static c30e_cctv_capture_status gpu_command_result_core(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle parent,
    const c30e_cctv_gpu_command_facts *facts,
    c30e_cctv_gpu_token *out_token, bool injected_entry) {
    if (!ctx || !out_token) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    memset(out_token, 0, sizeof(*out_token));
    if (!ctx->gpu_admitted) return C30E_CCTV_CAPTURE_UNSUPPORTED;
    if (ctx->lifecycle_terminal) return C30E_CCTV_CAPTURE_UNSUPPORTED;
    if (!facts) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (ctx->detailed_closed) return C30E_CCTV_CAPTURE_UNSUPPORTED;
    if (!ctx->stack_size) return C30E_CCTV_CAPTURE_INVALID_STATE;
    /* E2.3c1-M0R (M0-F01): the complete command-fact matrix is validated
     * before any identity allocation, slot write or emission (§0.2). */
    if (!gpu_validate_command_facts(facts, injected_entry))
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    /* E2.3c1-M0R2 (obligation 1): bind the expected work units to the
     * individual output slices from the actual synchronous command
     * geometry. A submitted command's covered units must divide exactly
     * by its dispatch multiplicity (the supported uniform output
     * geometry); the exact per-slice units are derived here, before any
     * allocation or emission. A non-uniform geometry cannot be exactly
     * accounted and is refused. */
    if (facts->submission == C30E_GPU_SUBMISSION_SUBMITTED &&
        facts->covered_units % facts->dispatch_count != 0)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    /* Parent ownership: an open envelope frame of the current forward. */
    capture_frame *p = NULL;
    for (unsigned i = 0; i < ctx->stack_size; i++)
        if (ctx->stack[i].id == parent.token) { p = &ctx->stack[i]; break; }
    if (!p || p->forward != ctx->current_forward ||
        (p->kind != C30E_CAPTURE_FORWARD && p->layer != facts->layer))
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    /* Per-forward admission cap (§0.1/§0.3): a mathematical admission
     * bound independent of workload multiplicity. Cap closure refuses new
     * commands only; it never blocks settlement of admitted commands.
     * E2.3c1-M0R2 (obligation 2): the first authoritative admission
     * closure reason wins. */
    unsigned fi = ctx->forward_count - 1;
    if (ctx->gpu_admission_closed[fi] != C30E_GPU_ADMISSION_OPEN ||
        ctx->gpu_forward_commands[fi] >= ctx->gpu_cap) {
        ctx->gpu_admission_refusals++;
        if (ctx->gpu_admission_closed[fi] == C30E_GPU_ADMISSION_OPEN)
            ctx->gpu_admission_closed[fi] = C30E_GPU_ADMISSION_CAP;
        /* M0-F04: admission closure is a state change; settlement closure
         * recomputes from the authoritative admission state. */
        gpu_closure_recompute(ctx);
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    }
    uint64_t task_id = 0;
    if (!next_identity(ctx, UINT64_MAX, &task_id) ||
        ctx->gpu_command_cursor == UINT32_MAX ||
        ctx->gpu_command_cursor + 1 > 63u) {
        /* M0-F04: the forward lost its GPU observation capability; the
         * closure records the failure honestly (sticky, never recomputed
         * over). M0R2 (obligation 2): admission records the failure
         * reason explicitly (first authoritative reason wins). No partial
         * state is created. */
        ctx->scope.observation_failure = 1;
        ctx->gpu_observation_failure = 1;
        if (ctx->forward_count >= 1 && ctx->forward_count <= 2) {
            ctx->gpu_closure[ctx->forward_count - 1] =
                C30E_GPU_CLOSURE_OBSERVATION_FAILURE;
            if (ctx->gpu_admission_closed[ctx->forward_count - 1] ==
                C30E_GPU_ADMISSION_OPEN)
                ctx->gpu_admission_closed[ctx->forward_count - 1] =
                    C30E_GPU_ADMISSION_OBSERVATION_FAILURE;
        }
        return C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED;
    }
    unsigned slot_index =
        fi * C30E_GPU_CAP_MAX + ctx->gpu_forward_commands[fi];
    gpu_command_slot *s = &ctx->gpu_commands[slot_index];
    memset(s, 0, sizeof(*s));
    s->command_id = ++ctx->gpu_command_cursor;
    /* M0R2 (obligation 4): the settlement token carries the FULL
     * adapter-owned capture/request identity plus the run-local command
     * identity; settlement compares the complete identity exactly. The
     * footage task identity below is unchanged. */
    gpu_token_fill(&s->token, &ctx->identity, s->command_id);
    s->task_id = task_id;
    s->parent_task = p->id;
    s->forward_id = ctx->current_forward;
    s->forward_index = (uint8_t)(fi + 1);
    s->kind = facts->kind;
    s->phase = p->phase;
    s->facts = *facts;
    /* M0R2 (obligation 1): exact per-slice units for a published command
     * (uniform geometry validated above); 0 for every other command (no
     * settlement obligation). */
    if (facts->submission == C30E_GPU_SUBMISSION_SUBMITTED &&
        facts->publication == C30E_GPU_PUBLICATION_PUBLISHED)
        s->slice_units = facts->covered_units / facts->dispatch_count;
    *out_token = s->token;
    ctx->gpu_forward_commands[fi]++;
    if (ctx->gpu_forward_commands[fi] >= ctx->gpu_cap &&
        ctx->gpu_admission_closed[fi] == C30E_GPU_ADMISSION_OPEN)
        ctx->gpu_admission_closed[fi] = C30E_GPU_ADMISSION_CAP;
    /* Emit the backend-observed chain. An unknown terminal never becomes
     * an error or a completion; explicitly incomplete facts record
     * metadata only (§0.2). */
    c30e_cctv_capture_status rc = C30E_CCTV_CAPTURE_OK;
    if (facts->submission == C30E_GPU_SUBMISSION_NOT_SUBMITTED) {
        rc = gpu_emit_event(ctx, s, C30E_GPU_REFUSED, 0);
        if (rc == C30E_CCTV_CAPTURE_OK) {
            s->state = GPU_CMD_CLOSED_UNPUBLISHED;
            ctx->gpu_closed_unpublished++;
        } else {
            memset(&s->token, 0, sizeof(s->token));
            s->state = GPU_CMD_UNRESOLVED;
            ctx->gpu_unresolved++;
        }
    } else if (facts->submission == C30E_GPU_SUBMISSION_UNKNOWN) {
        /* Explicitly incomplete: no chain can be honestly derived. */
        s->state = GPU_CMD_CLOSED_UNPUBLISHED;
        s->observation_incomplete = 1;
        ctx->gpu_closed_unpublished++;
        ctx->gpu_incomplete++;
    } else {
        bool published = false;
        if (facts->encoded)
            rc = gpu_emit_event(ctx, s, C30E_GPU_ENCODE, 0);
        if (rc == C30E_CCTV_CAPTURE_OK)
            rc = gpu_emit_event(ctx, s, C30E_GPU_COMMIT, 0);
        if (rc == C30E_CCTV_CAPTURE_OK) {
            /* M0-F01: terminal facts follow the actual OBSERVED terminal.
             * A contradictory effective pair was already refused; an
             * unknown or OTHER observation is never translated into an
             * observed error or a successful completion. */
            if (facts->observed_terminal == C30E_GPU_TERMINAL_COMPLETED)
                rc = gpu_emit_event(ctx, s, C30E_GPU_COMPLETED, 0);
            else if (facts->observed_terminal == C30E_GPU_TERMINAL_ERROR)
                rc = gpu_emit_event(ctx, s, C30E_GPU_ERROR, 0);
            /* M0R2 (obligation 3): any unknown outcome dimension required
             * for complete observation stays explicitly incomplete, even
             * when another terminal dimension is known. */
            if ((facts->observed_terminal != C30E_GPU_TERMINAL_COMPLETED &&
                 facts->observed_terminal != C30E_GPU_TERMINAL_ERROR) ||
                (facts->effective_terminal != C30E_GPU_TERMINAL_COMPLETED &&
                 facts->effective_terminal != C30E_GPU_TERMINAL_ERROR)) {
                ctx->gpu_incomplete++;
                s->observation_incomplete = 1;
            }
        }
        if (rc == C30E_CCTV_CAPTURE_OK &&
            facts->publication == C30E_GPU_PUBLICATION_PUBLISHED) {
            rc = gpu_emit_event(ctx, s, C30E_GPU_PUBLISHED, 0);
            published = rc == C30E_CCTV_CAPTURE_OK;
        }
        if (rc != C30E_CCTV_CAPTURE_OK) {
            /* The loss path closed the window honestly; this command has
             * no surviving settlement obligation. */
            memset(&s->token, 0, sizeof(s->token));
            s->state = GPU_CMD_UNRESOLVED;
            ctx->gpu_unresolved++;
        } else if (published) {
            s->state = GPU_CMD_PENDING;
            s->published_units = facts->covered_units;
        } else {
            s->state = GPU_CMD_CLOSED_UNPUBLISHED;
            ctx->gpu_closed_unpublished++;
            if (facts->publication == C30E_GPU_PUBLICATION_UNKNOWN)
                /* M0-F04: an unknown publication fact leaves the command
                 * explicitly incompletely observed. */
                s->observation_incomplete = 1;
        }
        if (rc == C30E_CCTV_CAPTURE_OK) {
            uint32_t missing = 0;
            if (!facts->host_commit_ns) missing++;
            if (facts->encoded && !facts->host_encode_ns) missing++;
            if ((facts->observed_terminal == C30E_GPU_TERMINAL_COMPLETED ||
                 facts->observed_terminal == C30E_GPU_TERMINAL_ERROR) &&
                !facts->host_completed_ns) missing++;
            if (missing) ctx->gpu_timing_partial++;
            if (injected_entry)
                /* M0-F01: the injected outcome is distinguished in the
                 * bounded metadata; the footage preserves the actual
                 * observed terminal (an injected effective error is never
                 * emitted as an observed ERROR). */
                ctx->gpu_injected++;
        }
    }
    /* M0-F04: settlement closure tracks every command state change. */
    gpu_closure_recompute(ctx);
    return rc;
}

c30e_cctv_capture_status c30e_cctv_capture_gpu_command_result(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle parent,
    const c30e_cctv_gpu_command_facts *facts,
    c30e_cctv_gpu_token *out_token) {
    /* E2.3c1-M0R (M0-F01): the production constructor rejects every
     * injected fact; the fixture-only injection domain has exactly one
     * build-gated carrier. M0R2 (obligation 3): every fixture-only
     * outcome marker (including the test-injected refusal reason) is
     * rejected through this production entry point. */
    return gpu_command_result_core(ctx, parent, facts, out_token, false);
}

#ifdef C30E_CCTV_CAPTURE_TEST
c30e_cctv_capture_status c30e_cctv_capture_test_gpu_command_result_injected(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle parent,
    const c30e_cctv_gpu_command_facts *facts,
    c30e_cctv_gpu_token *out_token) {
    return gpu_command_result_core(ctx, parent, facts, out_token, true);
}
#endif

c30e_cctv_capture_status c30e_cctv_capture_gpu_command_disposition(
    c30e_cctv_capture *ctx, const c30e_cctv_gpu_token *token,
    uint64_t resolved_units, uint8_t disposition) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    if (!ctx->gpu_admitted) return C30E_CCTV_CAPTURE_UNSUPPORTED;
    if (ctx->lifecycle_terminal) return C30E_CCTV_CAPTURE_UNSUPPORTED;
    if (disposition != C30E_GPU_DISPOSITION_CONSUMED &&
        disposition != C30E_GPU_DISPOSITION_DISCARDED)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (gpu_token_is_null(token) || !resolved_units)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    gpu_command_slot *s = NULL;
    int found = 0;
    for (unsigned i = 0; i < GPU_COMMAND_SLOTS; i++) {
        /* M0R2 (obligation 4): the COMPLETE identity is compared exactly
         * at settlement — no hashed aliasing is possible. */
        if (!gpu_token_identity_equal(&ctx->gpu_commands[i].token, token))
            continue;
        found = 1;
        if (ctx->gpu_commands[i].state == GPU_CMD_PENDING) {
            s = &ctx->gpu_commands[i];
            break;
        }
    }
    if (!s) {
        /* Stale, duplicate, already-settled, wrong-context, wrong-forward
         * or obligation-free token: an explicit refusal with no recorder
         * call and no fabricated loss (§0.3). A refused settlement emits
         * nothing and modifies no command's disposition. */
        ctx->gpu_settlement_refusals++;
        return found ? C30E_CCTV_CAPTURE_UNSUPPORTED
                     : C30E_CCTV_CAPTURE_INVALID_STATE;
    }
    /* E2.3c1-M0R3: the aggregate interface belongs to single-output
     * commands only. MULTI settlement uses exact slice identities,
     * including the multiplicity-one case, so callers can never bypass
     * exact slice accounting by mixing identified and unidentified
     * settlements. The refusal changes no bitmap or counter other than
     * the settlement-refusal count and emits nothing. */
    if (s->facts.kind == C30E_GPU_COMMAND_MULTI) {
        ctx->gpu_settlement_refusals++;
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    }
    /* E2.3c1-M0R3: aggregate settlement is atomic, complete and
     * unambiguous for a single-output command — the quantity must equal
     * the complete published total exactly. Partial, excessive and
     * repeated quantities are refused BEFORE any settlement state is
     * modified (only the refusal counter changes), so a rejected
     * operation leaves the accounting intact and a subsequent legitimate
     * complete settlement succeeds. */
    if (resolved_units != s->published_units) {
        ctx->gpu_settlement_refusals++;
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    }
    /* The single complete disposition records the command-level
     * settlement fact at the actual caller boundary (a single aggregate
     * disposition is homogeneous by construction; the frozen validator's
     * TERMINAL_EXCL prohibition is never violated). */
    if (disposition == C30E_GPU_DISPOSITION_CONSUMED)
        s->consumed_units += resolved_units;
    else
        s->discarded_units += resolved_units;
    return gpu_settle_finalize(ctx, s);
}

c30e_cctv_capture_status c30e_cctv_capture_gpu_command_settle_slice(
    c30e_cctv_capture *ctx, const c30e_cctv_gpu_token *token,
    uint32_t slice_id, uint64_t resolved_units, uint8_t disposition) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    if (!ctx->gpu_admitted) return C30E_CCTV_CAPTURE_UNSUPPORTED;
    if (ctx->lifecycle_terminal) return C30E_CCTV_CAPTURE_UNSUPPORTED;
    if (disposition != C30E_GPU_DISPOSITION_CONSUMED &&
        disposition != C30E_GPU_DISPOSITION_DISCARDED)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (gpu_token_is_null(token) || !resolved_units)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    /* E2.3c1-M0R (M0-F02): the zero slice is command-independent domain
     * misuse (invalid argument); the dispatch bound is command-dependent
     * and is checked against the located slot below. */
    if (!slice_id) return C30E_CCTV_CAPTURE_INVALID_STATE;
    gpu_command_slot *s = NULL;
    int found = 0;
    for (unsigned i = 0; i < GPU_COMMAND_SLOTS; i++) {
        /* M0R2 (obligation 4): the COMPLETE identity is compared exactly
         * at settlement — no hashed aliasing is possible. */
        if (!gpu_token_identity_equal(&ctx->gpu_commands[i].token, token))
            continue;
        found = 1;
        if (ctx->gpu_commands[i].state == GPU_CMD_PENDING) {
            s = &ctx->gpu_commands[i];
            break;
        }
    }
    if (!s) {
        /* Same explicit refusal semantics as the aggregate interface: no
         * recorder call, no fabricated loss, no other command's
         * disposition touched. */
        ctx->gpu_settlement_refusals++;
        return found ? C30E_CCTV_CAPTURE_UNSUPPORTED
                     : C30E_CCTV_CAPTURE_INVALID_STATE;
    }
    /* E2.3c1-M0R3: identified (slice) settlement belongs to MULTI
     * commands, including the multiplicity-one case. Single-output
     * commands settle through the atomic complete aggregate interface;
     * mixing aggregate and identified settlement is prevented in both
     * directions. The refusal changes no bitmap or counter other than
     * the settlement-refusal count and emits nothing. */
    if (s->facts.kind != C30E_GPU_COMMAND_MULTI) {
        ctx->gpu_settlement_refusals++;
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    }
    /* E2.3c1-M0R (M0-F02): the slice identity is bounded by the command's
     * own dispatch multiplicity; above-multiplicity slices are invalid
     * arguments, not refused settlement obligations. */
    if (slice_id > s->facts.dispatch_count)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    unsigned bit = slice_id - 1u;
    if (s->settled_slices[bit >> 6] & (1ULL << (bit & 63u))) {
        /* A repeated settlement of ONE slice is explicitly refused — it
         * can never be confused with the settlement of a different
         * slice. No state change, no emission. */
        ctx->gpu_settlement_refusals++;
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    }
    /* E2.3c1-M0R2 (obligation 1): exact slice accounting. A slice carries
     * exactly the per-slice units derived from the command's uniform
     * synchronous geometry at the publication boundary; an incorrect
     * quantity is refused WITHOUT modifying the slice bitmap or the
     * reconciliation counters (the check precedes every state change).
     * Every declared slice must receive exactly one complete disposition
     * before the command-level settlement fact may be emitted: with exact
     * per-slice quantities and one settlement per slice, the aggregate
     * reaches the published total if and only if every declared slice has
     * been settled. */
    if (resolved_units != s->slice_units) {
        ctx->gpu_settlement_refusals++;
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    }
    s->settled_slices[bit >> 6] |= 1ULL << (bit & 63u);
    if (disposition == C30E_GPU_DISPOSITION_CONSUMED)
        s->consumed_units += resolved_units;
    else
        s->discarded_units += resolved_units;
    /* E2.3c1-M0R3: legitimate incremental reconciliation across distinct
     * identified slices is preserved; the command-level fact follows only
     * from exact conservation (gpu_settle_finalize requires the reconciled
     * total to equal the published total exactly — never merely reaching
     * or exceeding it). */
    if (s->consumed_units + s->discarded_units < s->published_units)
        return C30E_CCTV_CAPTURE_OK;   /* partial: accumulate, no event */
    return gpu_settle_finalize(ctx, s);
}

c30e_cctv_capture_status c30e_cctv_capture_get_gpu_scope(
    const c30e_cctv_capture *ctx, c30e_cctv_gpu_scope *out) {
    if (!ctx || !out) return C30E_CCTV_CAPTURE_INVALID_STATE;
    memset(out, 0, sizeof(*out));
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    out->version = 2;
    out->admitted = ctx->gpu_admitted;
    out->observation_failure = ctx->gpu_observation_failure;
    out->cap_per_forward = ctx->gpu_cap;
    out->device_id = ctx->gpu_device_id;
    out->queue_id = ctx->gpu_queue_id;
    out->forwards_admitted = (uint16_t)ctx->forward_count;
    memcpy(out->admission_closed, ctx->gpu_admission_closed,
           sizeof(out->admission_closed));
    memcpy(out->closure, ctx->gpu_closure, sizeof(out->closure));
    memcpy(out->commands_admitted, ctx->gpu_forward_commands,
           sizeof(out->commands_admitted));
    out->gpu_events_emitted = ctx->gpu_events;
    out->commands_settled = ctx->gpu_settled;
    out->commands_closed_unpublished = ctx->gpu_closed_unpublished;
    out->commands_unresolved = ctx->gpu_unresolved;
    out->commands_mixed = ctx->gpu_mixed;
    out->commands_incomplete = ctx->gpu_incomplete;
    out->settlement_refusals = ctx->gpu_settlement_refusals;
    out->admission_refusals = ctx->gpu_admission_refusals;
    out->timing_partial = ctx->gpu_timing_partial;
    out->commands_injected = ctx->gpu_injected;
    return C30E_CCTV_CAPTURE_OK;
}

c30e_cctv_capture_status c30e_cctv_capture_forward_begin(
    c30e_cctv_capture *ctx, uint32_t rows, c30e_phase phase,
    c30e_cctv_capture_handle *out) {
    if (!ctx || !out) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    if (ctx->stack_size != 0 ||
        phase < C30E_PHASE_PREFILL || phase > C30E_PHASE_MAINTENANCE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    /* A closed detailed window admits no further forward. The first closure
     * reason (profile limit, unsupported forward, observation failure or
     * cancellation) remains the authoritative disposition. */
    if (ctx->detailed_closed)
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    /* E2.3c1-A-R4 R3-F01: typed admission precondition. The bounded
     * profile reserves three request lifecycle records across the
     * request: two nonterminal request admission records and one
     * DEDICATED request terminal record. The first (and every further)
     * typed admission requires the terminal reservation to be intact:
     *   - no request terminal (COMPLETED/CANCELLED) may have been emitted
     *     earlier — a genuine request terminal ends the observation
     *     window, so no further computational forward is admitted after
     *     it (this covers the near-full-ring and excess-emission
     *     counterexamples as well: the counted sequence is refused
     *     before any ring capacity is committed to the plan);
     *   - earlier nonterminal records must not exceed the two reserved
     *     nonterminal slots (the duplicate-BEGIN counterexample: three
     *     nonterminal records consume the whole three-record reservation
     *     and would trap the legitimate request terminal).
     * Pre-forward lifecycle emissions run in accepted legacy mode and
     * are unbounded (counted, not refused); pre-forward ring consumption
     * equals the accepted lifecycle record count, so admitting at
     * N <= 2, T = 0 also guarantees the 1,023-slot plan fits with the
     * 3/726/76/218 reservation intact. The refusal is an explicit
     * admission refusal: it emits nothing, makes no recorder call,
     * fabricates no observation loss, leaves the scope unopened and
     * keeps the context in accepted legacy lifecycle-only mode, where
     * the legitimate request terminal remains emittable. */
    if (ctx->lifecycle_terminal ||
        ctx->lifecycle_nonterminal > LIFECYCLE_NONTERMINAL_RESERVATION)
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    if (ctx->forward_count >= 2) {
        ctx->detailed_closed = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_PROFILE_LIMIT;
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    }
    /* Detailed profile intentionally supports the ordinary prefill/decode
     * main-trunk path only; unsupported forward closes before observation. */
    if (!rows || phase == C30E_PHASE_VERIFY ||
        phase == C30E_PHASE_MAINTENANCE ||
        (phase != C30E_PHASE_PREFILL && rows != 1)) {
        ctx->detailed_closed = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_UNSUPPORTED_FORWARD;
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    }
    uint64_t forward_id = ctx->identity.forward_id;
    if (ctx->forward_count &&
        !next_identity(ctx, UINT32_MAX, &forward_id)) {
        /* R1-F04: second-forward identity exhaustion is a failure-driven
         * closure. The refusal emits nothing and fabricates no handle; the
         * window closes with the authoritative observation-failure
         * disposition and admits no further forward. No recorder record is
         * lost, so capture quality is not degraded. */
        ctx->scope.observation_failure = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
        ctx->detailed_closed = 1;
        return C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED;
    }
    ctx->scope.scope_opened = 1;
    ctx->scope.disposition = C30E_CAPTURE_SCOPE_OPEN;
    ctx->forward_events = 0;
    c30e_cctv_capture_status rc = begin_envelope(
        ctx, ctx->identity.task_id, (uint32_t)forward_id, 0,
        (uint8_t)phase, rows, C30E_CAPTURE_FORWARD, out);
    if (rc == C30E_CCTV_CAPTURE_OK) {
        ctx->current_forward = (uint32_t)forward_id;
        ctx->forward_count++;
        ctx->scope.selected_forward_count = ctx->forward_count;
        ctx->scope.selected_forward_ids[ctx->forward_count - 1] =
            ctx->current_forward;
    } else if (rc == C30E_CCTV_CAPTURE_IDENTITY_EXHAUSTED) {
        /* R1-F04: a refused forward envelope is a failure-driven closure.
         * begin_envelope emitted nothing, pushed no frame and already
         * flagged the observation failure; the window closes so no further
         * forward is admitted. (Emission-loss refusals close the window
         * inside the loss path itself.) */
        ctx->detailed_closed = 1;
        ctx->scope.scope_closed = 1;
        if (ctx->scope.disposition == C30E_CAPTURE_SCOPE_OPEN)
            ctx->scope.disposition =
                C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
    }
    return rc;
}

c30e_cctv_capture_status c30e_cctv_capture_envelope_begin(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle parent,
    c30e_cctv_capture_kind kind, uint32_t layer,
    c30e_cctv_capture_handle *out) {
    if (!ctx || !out) return C30E_CCTV_CAPTURE_INVALID_STATE;
    /* Runtime-OFF noninterference: every typed constructor reports DISABLED
     * on the shared disabled context, consistent with forward_begin and
     * emit_task_state, without touching the recorder. */
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (kind < C30E_CAPTURE_LAYER || kind > C30E_CAPTURE_MOE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    if (ctx->detailed_closed ||
        !ctx->stack_size || ctx->stack[ctx->stack_size - 1].id != parent.token ||
        layer >= 40)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    unsigned fi = ctx->forward_count - 1;
    capture_frame *p = &ctx->stack[ctx->stack_size - 1];
    if ((p->kind == C30E_CAPTURE_FORWARD && kind != C30E_CAPTURE_LAYER) ||
        (p->kind == C30E_CAPTURE_LAYER &&
         kind != C30E_CAPTURE_ATTENTION && kind != C30E_CAPTURE_DELTANET &&
         kind != C30E_CAPTURE_MOE) ||
        (p->kind != C30E_CAPTURE_FORWARD && p->kind != C30E_CAPTURE_LAYER))
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (p->kind == C30E_CAPTURE_LAYER && p->layer != layer)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    uint8_t *seen = kind == C30E_CAPTURE_LAYER ? &ctx->seen_layers[fi][layer] :
                    kind == C30E_CAPTURE_MOE ? &ctx->seen_moe[fi][layer] :
                    &ctx->seen_operations[fi][layer];
    if (*seen || ctx->forward_events > 360u)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    /* R1-F01: refuse an operation kind that contradicts the supported
     * interleaved topology binding at BOTH Attention and DeltaNet layers.
     * The refusal is explicit and per envelope; it never substitutes an
     * assumed topology and does not close the window. */
    if ((kind == C30E_CAPTURE_ATTENTION &&
         !capture_topology_is_attention(layer)) ||
        (kind == C30E_CAPTURE_DELTANET &&
         capture_topology_is_attention(layer)))
        return C30E_CCTV_CAPTURE_UNSUPPORTED;
    c30e_cctv_capture_status rc = begin_envelope(
        ctx, p->id, ctx->current_forward, layer, p->phase, p->rows, kind, out);
    if (rc == C30E_CCTV_CAPTURE_OK) *seen = 1;
    return rc;
}

static c30e_cctv_capture_status finish_envelope(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle handle, bool aborting) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;
    /* Runtime-OFF noninterference: cancellation/completion on the shared
     * disabled context reports DISABLED without touching the recorder. */
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    if (!handle.token) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (!ctx->stack_size)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    c30e_cctv_capture_status cascade_rc = C30E_CCTV_CAPTURE_OK;
    if (aborting && ctx->stack[ctx->stack_size - 1].id != handle.token) {
        /* Ancestor cancellation: the accepted contract closes an abandoned
         * subtree with its target. Open descendants are cancelled
         * innermost-first, each with a terminal CANCELLED record and never a
         * completion. A refused terminal record is an explicit observation
         * failure; the target is still closed so no envelope is stranded. */
        unsigned pos = ctx->stack_size;
        while (pos > 0 && ctx->stack[pos - 1].id != handle.token) pos--;
        if (!pos) return C30E_CCTV_CAPTURE_INVALID_STATE;
        while (ctx->stack_size > pos) {
            capture_frame descendant = ctx->stack[--ctx->stack_size];
            c30e_cctv_capture_status rc = emit_envelope_event(
                ctx, &descendant, C30E_TASK_CANCELLED, 0);
            if (rc != C30E_CCTV_CAPTURE_OK &&
                cascade_rc == C30E_CCTV_CAPTURE_OK)
                cascade_rc = rc;
        }
    } else if (ctx->stack[ctx->stack_size - 1].id != handle.token) {
        /* Completion is strictly last-in-first-out; a parent cannot be
         * completed while a child remains open. */
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    }
    capture_frame f = ctx->stack[--ctx->stack_size];
    uint64_t now = 0, elapsed = 0;
    bool timed = f.started != UINT64_MAX && capture_now(&now) && now >= f.started;
    if (!timed) {
        ctx->scope.timing_unavailable = 1;
        ctx->scope.observation_failure = 1;
    } else elapsed = now - f.started;
    c30e_cctv_capture_status rc = emit_envelope_event(
        ctx, &f, aborting ? C30E_TASK_CANCELLED : C30E_TASK_END, 0);
    if (rc == C30E_CCTV_CAPTURE_OK && !aborting)
        rc = emit_envelope_event(ctx, &f, C30E_TASK_COMPLETED,
                                 timed ? elapsed : 0);
    if (cascade_rc != C30E_CCTV_CAPTURE_OK) rc = cascade_rc;
    if (!ctx->stack_size && f.kind == C30E_CAPTURE_FORWARD)
        ctx->current_forward = 0;
    if (aborting) {
        ctx->detailed_closed = 1;
        ctx->scope.observation_failure = 1;
        ctx->scope.scope_closed = 1;
        ctx->scope.disposition = C30E_CAPTURE_SCOPE_OBSERVATION_FAILURE;
    }
    /* E2.3c1-M0R2 (obligation 2): the owning forward's GPU admission
     * closes explicitly when the forward ends, is cancelled, or is
     * abandoned (all three funnel through this pop; forwards are admitted
     * sequentially, so the popped FORWARD frame is the last admitted
     * forward). The first authoritative admission reason wins: an earlier
     * cap closure or observation failure is preserved, and a normal
     * forward closure is explicitly distinguishable from both. A
     * finalized GPU scope therefore never remains OPEN. */
    if (ctx->gpu_admitted && f.kind == C30E_CAPTURE_FORWARD &&
        ctx->forward_count >= 1 && ctx->forward_count <= 2) {
        unsigned fi = ctx->forward_count - 1;
        if (ctx->gpu_admission_closed[fi] == C30E_GPU_ADMISSION_OPEN)
            ctx->gpu_admission_closed[fi] =
                C30E_GPU_ADMISSION_FORWARD_CLOSED;
    }
    /* E2.3c1-M0: parent closure reconciles pending GPU commands into
     * honest incomplete metadata; no consumption or discard is fabricated
     * (§0.3). A no-op scan for contexts without GPU admissions. */
    gpu_reconcile_orphans(ctx);
    return rc;
}

c30e_cctv_capture_status c30e_cctv_capture_envelope_end(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle handle) {
    return finish_envelope(ctx, handle, false);
}

c30e_cctv_capture_status c30e_cctv_capture_envelope_abort(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle handle) {
    return finish_envelope(ctx, handle, true);
}
#else
c30e_cctv_capture_status c30e_cctv_capture_forward_begin(
    c30e_cctv_capture *ctx, uint32_t rows, c30e_phase phase,
    c30e_cctv_capture_handle *out) {
    (void)ctx; (void)rows; (void)phase; (void)out;
    return C30E_CCTV_CAPTURE_DISABLED;
}
c30e_cctv_capture_status c30e_cctv_capture_envelope_begin(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle parent,
    c30e_cctv_capture_kind kind, uint32_t layer,
    c30e_cctv_capture_handle *out) {
    (void)ctx; (void)parent; (void)kind; (void)layer; (void)out;
    return C30E_CCTV_CAPTURE_DISABLED;
}
c30e_cctv_capture_status c30e_cctv_capture_envelope_end(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle handle) {
    (void)ctx; (void)handle; return C30E_CCTV_CAPTURE_DISABLED;
}
c30e_cctv_capture_status c30e_cctv_capture_envelope_abort(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle handle) {
    (void)ctx; (void)handle; return C30E_CCTV_CAPTURE_DISABLED;
}
c30e_cctv_capture_status c30e_cctv_capture_gpu_profile_admit(
    c30e_cctv_capture *ctx, uint32_t cap_per_forward,
    uint32_t device_id, uint32_t queue_id) {
    (void)ctx; (void)cap_per_forward; (void)device_id; (void)queue_id;
    return C30E_CCTV_CAPTURE_DISABLED;
}
c30e_cctv_capture_status c30e_cctv_capture_gpu_command_result(
    c30e_cctv_capture *ctx, c30e_cctv_capture_handle parent,
    const c30e_cctv_gpu_command_facts *facts,
    c30e_cctv_gpu_token *out_token) {
    (void)ctx; (void)parent; (void)facts;
    if (out_token) memset(out_token, 0, sizeof(*out_token));
    return C30E_CCTV_CAPTURE_DISABLED;
}
c30e_cctv_capture_status c30e_cctv_capture_gpu_command_disposition(
    c30e_cctv_capture *ctx, const c30e_cctv_gpu_token *token,
    uint64_t resolved_units, uint8_t disposition) {
    (void)ctx; (void)token; (void)resolved_units; (void)disposition;
    return C30E_CCTV_CAPTURE_DISABLED;
}
c30e_cctv_capture_status c30e_cctv_capture_gpu_command_settle_slice(
    c30e_cctv_capture *ctx, const c30e_cctv_gpu_token *token,
    uint32_t slice_id, uint64_t resolved_units, uint8_t disposition) {
    (void)ctx; (void)token; (void)slice_id;
    (void)resolved_units; (void)disposition;
    return C30E_CCTV_CAPTURE_DISABLED;
}
c30e_cctv_capture_status c30e_cctv_capture_get_gpu_scope(
    const c30e_cctv_capture *ctx, c30e_cctv_gpu_scope *out) {
    if (out) memset(out, 0, sizeof(*out));
    (void)ctx;
    return C30E_CCTV_CAPTURE_DISABLED;
}
#endif

c30e_cctv_capture_status c30e_cctv_capture_finalize(
    c30e_cctv_capture *ctx, c30e_cctv_evidence **out_evidence) {
    if (!out_evidence) return C30E_CCTV_CAPTURE_INVALID_STATE;
#if C30E_CCTV_COMPILE_ENABLED
    return finish_capture(ctx, false, out_evidence);
#else
    if (out_evidence) *out_evidence = NULL;
    return ctx ? C30E_CCTV_CAPTURE_DISABLED : C30E_CCTV_CAPTURE_INVALID_STATE;
#endif
}

c30e_cctv_capture_status c30e_cctv_capture_abandon(
    c30e_cctv_capture *ctx, c30e_cctv_evidence **out_evidence) {
    if (!out_evidence) return C30E_CCTV_CAPTURE_INVALID_STATE;
#if C30E_CCTV_COMPILE_ENABLED
    return finish_capture(ctx, true, out_evidence);
#else
    if (out_evidence) *out_evidence = NULL;
    return ctx ? C30E_CCTV_CAPTURE_DISABLED : C30E_CCTV_CAPTURE_INVALID_STATE;
#endif
}

c30e_cctv_capture_status c30e_cctv_capture_context_destroy(
    c30e_cctv_capture **handle) {
    if (!handle) return C30E_CCTV_CAPTURE_INVALID_STATE;
    c30e_cctv_capture *ctx = *handle;
    if (!ctx) return C30E_CCTV_CAPTURE_OK;
    if (ctx == &g_disabled_context) {
        *handle = NULL;
        return C30E_CCTV_CAPTURE_DISABLED;
    }
#if C30E_CCTV_COMPILE_ENABLED
    if (ctx->owner_set && !is_owner_thread(ctx) && ctx->recorder_owned)
        return C30E_CCTV_CAPTURE_WRONG_THREAD;

    if (ctx->recorder_owned) {
        c30e_cctv_evidence *discarded_evidence = NULL;
        c30e_cctv_capture_status finish_status =
            finish_capture(ctx, true, &discarded_evidence);
        if (discarded_evidence)
            c30e_cctv_capture_evidence_release(discarded_evidence);
        if (finish_status != C30E_CCTV_CAPTURE_OK) {
            cleanup_owned(ctx);
            if (ctx->recorder_owned) return ctx->status;
        }
    }
    if (ctx->sink.events) c30e_cctv_sink_free(&ctx->sink);
    if (ctx->evidence) {
        free(ctx->evidence->events);
        free(ctx->evidence);
    }
    c30e_cctv_capture_status result = ctx->status;
    free(ctx);
    *handle = NULL;
    return result;
#else
    (void)ctx;
    return C30E_CCTV_CAPTURE_DISABLED;
#endif
}

void c30e_cctv_capture_evidence_release(c30e_cctv_evidence *evidence) {
    if (!evidence) return;
#if C30E_CCTV_COMPILE_ENABLED
    free(evidence->events);
    free(evidence);
#else
    (void)evidence;
#endif
}

#ifdef C30E_CCTV_CAPTURE_TEST
void c30e_cctv_capture_test_fail_operations(uint32_t mask) {
    g_test_fail_operations = mask;
}

#if C30E_CCTV_COMPILE_ENABLED
/*
 * Test-only reserved-capacity stand-in (E2.3c1-A-R2 R1-F03). Emits one
 * fixture-only unlabelled TASK record under the request identity so the
 * qualification plans can prove the reserved terminal capacity fits the
 * planned allocation. Build-gated; never a production raw-event interface;
 * it does not consume the typed lifecycle reservation and is not a C30d
 * observation.
 */
c30e_cctv_capture_status c30e_cctv_capture_test_emit_reserved_stand_in(
    c30e_cctv_capture *ctx) {
    if (!ctx) return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (is_disabled(ctx)) return C30E_CCTV_CAPTURE_DISABLED;
    if (ctx->state != C30E_CCTV_CAPTURE_STATE_ACTIVE)
        return C30E_CCTV_CAPTURE_INVALID_STATE;
    if (!is_owner_thread(ctx)) return C30E_CCTV_CAPTURE_WRONG_THREAD;
    return emit_lifecycle_record(ctx, C30E_TASK_COMPLETED, false);
}
#endif

uint32_t c30e_cctv_capture_test_pending_fail_operations(void) {
    return g_test_fail_operations;
}

void c30e_cctv_capture_test_fail_allocation(unsigned allocation_index) {
    g_test_fail_allocation_index = allocation_index;
    g_test_adapter_allocation_count = 0;
}

void c30e_cctv_capture_test_force_identity_cursor(uint64_t value) {
    g_test_identity_cursor = value;
}

void c30e_cctv_capture_test_force_context_identity_cursor(
    c30e_cctv_capture *ctx, uint64_t value) {
    if (ctx && ctx != &g_disabled_context) ctx->identity_cursor = value;
}

void c30e_cctv_capture_test_fail_clock(int enabled) {
    g_test_fail_clock = enabled != 0;
}

void c30e_cctv_capture_test_force_clock_ns(uint64_t forced_ns, int enabled) {
    g_test_force_clock_ns = forced_ns;
    g_test_force_clock_enabled = enabled != 0;
}

uint64_t c30e_cctv_capture_test_phase_ns(int phase_index) {
    if (phase_index < 0 || phase_index >= C30E_CAPTURE_PHASE_COUNT) return 0;
    return g_test_phase_ns[phase_index];
}

uint64_t c30e_cctv_capture_test_adapter_allocation_count(void) {
    return g_test_adapter_allocation_count;
}

void c30e_cctv_capture_test_reset(void) {
    g_test_fail_operations = 0;
    g_test_identity_cursor = 0;
    g_test_adapter_allocation_count = 0;
    g_test_fail_allocation_index = 0;
    g_test_fail_clock = 0;
    g_test_force_clock_ns = 0;
    g_test_force_clock_enabled = 0;
    memset(g_test_phase_ns, 0, sizeof(g_test_phase_ns));
}
#endif
