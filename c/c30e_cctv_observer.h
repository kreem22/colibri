#ifndef C30E_CCTV_OBSERVER_H
#define C30E_CCTV_OBSERVER_H

/*
 * C30e E2.1e — Minimal Standalone Event Recorder (fixture synchronization closure)
 *
 * Accepted foundation (preserved): fixed preallocated producer-ring registry,
 * one producer per ring, one designated collector, exactly one ring->sink
 * transfer path, explicit admission/retirement, stable non-reused identities,
 * enforced aggregate allocation bound, explicit reserve/commit ownership,
 * independently inspectable event sink.
 *
 * Lifecycle serialization:
 *   init / shutdown / producer_register / producer_retire / producer_transfer /
 *   collector_bind / collector_unbind are serialized by one lifecycle mutex.
 *   Reservation, commit, collection and discard use a non-blocking atomic
 *   in-flight gate (NO mutex in the event publication hot path) so destruction
 *   cannot proceed while any of them can still touch recorder memory. The
 *   gate is a single-total-order (seq_cst) admission protocol: increment the
 *   in-flight count, then read the lifecycle; shutdown stores SHUTTING_DOWN,
 *   then reads the same count. All four operations are seq_cst so no operation
 *   can observe ACTIVE while shutdown observes zero in-flight operations.
 *
 * Synchronized diagnostic access:
 *   c30e_cctv_get_stats uses the same admission gate (or, when the recorder is
 *   not admitting, reports only global counters) and reads only atomics, so it
 *   cannot race with destruction. Each field of a live snapshot is individually
 *   atomic, but the snapshot is NOT a transactionally consistent point-in-time
 *   view: fields may be sampled on either side of a concurrent update. Exact
 *   conservation assertions require quiescence or explicit synchronization
 *   (barriers) with the producer/collector. c30e_cctv_get_manifest and
 *   c30e_cctv_get_final_stats copy under the lifecycle mutex.
 *
 *   Accounting across shutdown/reinit boundaries: the final snapshot is taken
 *   immediately before successful destruction and is immutable afterwards.
 *   Event attempts made while OFF are counted in LIVE stats (attempted +
 *   dropped_shutdown) but not in the already-frozen final snapshot. A later
 *   successful init resets all live counters and invalidates the final
 *   snapshot; callers must not compare live counters from different runs.
 *
 * emit_tag shutdown interleaving:
 *   If commit is refused because a shutdown transition is observed between a
 *   successful reserve and its commit, emit_tag abandons that reservation
 *   (cursor rollback, abandoned++, outstanding--) and returns BUSY. No
 *   reservation is stranded and subsequent publication remains possible.
 *
 * Ownership:
 *   Producer ownership is bound to an explicit id and enforced by a per-ring
 *   atomic "busy" gate held from reserve to commit/abandon. A synchronized
 *   transfer is only accepted while no reservation is outstanding; two threads
 *   racing on one id cannot both publish. Collector ownership is bound to the
 *   thread that called collector_bind; only that thread may collect, discard,
 *   or unbind. Concurrent misuse is refused, not silently serialized.
 *
 * Producer limit:
 *   config.max_producers is a LIFETIME REGISTRATION limit, not a concurrent
 *   producer limit. A retired slot is never reused for a new identity within a
 *   run. Turnover beyond the configured limit is NOT supported; production-
 *   compatible producer turnover is a deferred obligation.
 *
 * Memory ownership:
 *   Recorder-owned: the ring descriptor array and the contiguous event store,
 *   both allocated by c30e_cctv_init and freed only by c30e_cctv_shutdown after
 *   quiescence. Caller-owned: the sink and its event copies, allocated by
 *   c30e_cctv_sink_init and released by c30e_cctv_sink_free; the recorder never
 *   frees or retains sink memory.
 *
 * Deferred (explicitly incomplete — NOT implemented here): completion queue,
 * clock calibration / Metal time conversion, Perfetto/protobuf conversion,
 * privacy filtering, trace validation, production instrumentation, automatic
 * collector thread, advanced analysis / hardware counters, producer turnover.
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <pthread.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Schema ---- */
#define C30E_CCTV_SCHEMA_VERSION 1
#define C30E_CCTV_SCHEMA_STRING "c30e-cctv/v1"

/* ---- Return codes ---- */
#define C30E_CCTV_OK            0
#define C30E_CCTV_BUSY         -1   /* lifecycle active op / owner still present */
#define C30E_CCTV_INCOMPLETE   -2   /* pending events not collected / not accounted */
#define C30E_CCTV_EXHAUSTED    -3   /* lifetime registration limit reached */
#define C30E_CCTV_INVALID      -4   /* bad id, owner, or argument */
#define C30E_CCTV_NOMEM        -5   /* allocation failure / insufficient budget */
#define C30E_CCTV_DUPLICATE    -6   /* sink saw an already-seen identity */
#define C30E_CCTV_SINK_FULL    -7   /* sink capacity exhausted */

/* ---- Tiers ---- */
typedef enum {
    C30E_CCTV_TIER_OFF = 0,
    C30E_CCTV_TIER_BASELINE = 1,
    C30E_CCTV_TIER_DETAILED = 2
} c30e_cctv_tier;

typedef enum { C30E_CLOCK_HOST_MONOTONIC = 1, C30E_CLOCK_UNAVAILABLE = 255 } c30e_clock_domain;
typedef enum { C30E_GRADE_DIRECT = 1, C30E_GRADE_INFERRED = 2, C30E_GRADE_UNAVAILABLE = 3 } c30e_observation_grade;

typedef enum {
    C30E_EV_TASK = 1, C30E_EV_EDGE = 2, C30E_EV_CPU = 3, C30E_EV_SYNC = 4,
    C30E_EV_GPU = 5, C30E_EV_RESOURCE = 6, C30E_EV_OBSERVER = 7,
    C30E_EV_PHASE = 8, C30E_EV_REQUEST = 9
} c30e_event_family;

typedef enum {
    C30E_TASK_CREATED = 1, C30E_TASK_READY = 2, C30E_TASK_ASSIGNED = 3,
    C30E_TASK_BEGIN = 4, C30E_TASK_END = 5, C30E_TASK_COMPLETED = 6,
    C30E_TASK_CANCELLED = 7, C30E_TASK_CPU_DIRECT = 8,
    C30E_TASK_CPU_RECOMPUTED = 9, C30E_TASK_GPU_COMPLETED = 10,
    C30E_TASK_GPU_DISCARDED = 11
} c30e_task_state;

typedef enum {
    C30E_EDGE_DATA = 1, C30E_EDGE_STATE = 2, C30E_EDGE_BARRIER = 3,
    C30E_EDGE_RESOURCE = 4, C30E_EDGE_POLICY = 5
} c30e_edge_type;

typedef enum {
    C30E_GPU_ENCODE = 1, C30E_GPU_COMMIT = 2, C30E_GPU_SCHEDULED = 3,
    C30E_GPU_COMPLETED = 4, C30E_GPU_PUBLISHED = 5, C30E_GPU_CONSUMED = 6,
    C30E_GPU_DISCARDED = 7, C30E_GPU_ERROR = 8, C30E_GPU_REFUSED = 9
} c30e_gpu_state;

typedef enum {
    C30E_GPU_REFUSAL_NONE = 0, C30E_GPU_REFUSAL_ADMISSION = 1,
    C30E_GPU_REFUSAL_ARGUMENT = 2, C30E_GPU_REFUSAL_RESOLVE = 3,
    C30E_GPU_REFUSAL_RESOURCE = 4, C30E_GPU_REFUSAL_ENCODE = 5,
    C30E_GPU_REFUSAL_UNSUPPORTED = 6, C30E_GPU_REFUSAL_TEST_INJECTED = 7
} c30e_gpu_refusal;

typedef enum {
    C30E_PHASE_PREFILL = 1, C30E_PHASE_DECODE = 2,
    C30E_PHASE_VERIFY = 3, C30E_PHASE_MAINTENANCE = 4
} c30e_phase;

/* ---- Bounds ---- */
#define C30E_CCTV_MAX_EVENT_SIZE 512
#define C30E_CCTV_RING_CAPACITY 256
#define C30E_CCTV_MAX_PRODUCERS 8             /* default lifetime registration limit */
#define C30E_CCTV_MAX_PRODUCERS_HARD 256      /* hard lifetime ceiling */
#define C30E_CCTV_RING_MIN_CAPACITY 2
#define C30E_CCTV_RING_MAX_CAPACITY 65536
#define C30E_CCTV_RUN_ID_BYTES 16
#define C30E_CCTV_REQUEST_ID_BYTES 16
#define C30E_CCTV_SOURCE_SYMBOL_MAX 64
#define C30E_CCTV_PIPELINE_LABEL_MAX 64
#define C30E_CCTV_DEFAULT_BYTE_BUDGET (64ULL * 1024ULL * 1024ULL)

/* ---- Event header ---- */
typedef struct {
    uint32_t schema_version;
    uint32_t event_family;
    uint32_t event_size;
    uint64_t timestamp_ns;
    uint8_t clock_domain;
    uint8_t observation_grade;
    uint8_t validity_flags;
    /* Saturating 8-bit view of the full-width epoch. 255 means ">= 255";
     * the exact value is always available in c30e_cctv_stats.drop_epoch.
     * Coverage: one increment per event lost to capacity, retired access,
     * ownership conflict, shutdown admission refusal, or explicit discard. */
    uint8_t drop_epoch;
    uint8_t run_id[C30E_CCTV_RUN_ID_BYTES];
    uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES];
    uint32_t forward_id;
    uint32_t layer;
    uint8_t phase;
    uint64_t task_id;                 /* payload tag used by fixtures */
    uint64_t parent_task_id;
    uint32_t producer_id;
    uint32_t producer_sequence;
} c30e_cctv_event_header;

/* ---- Payloads (schema retained; minimal subset exercised here) ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t task_state;
    uint64_t work_units, work_rows, elapsed_ns, scheduled_cpu_ns;
    uint8_t block_reason;
    int32_t omp_worker_id;
    int64_t os_tid;
    char source_symbol[C30E_CCTV_SOURCE_SYMBOL_MAX];
} c30e_cctv_task_event;

typedef struct {
    c30e_cctv_event_header hdr;
    uint64_t predecessor_task_id, successor_task_id;
    uint8_t edge_type, observed;
    char source_rule[C30E_CCTV_SOURCE_SYMBOL_MAX];
} c30e_cctv_edge_event;

typedef struct {
    c30e_cctv_event_header hdr;
    int32_t omp_team_size, omp_worker_id;
    int64_t os_tid;
    uint64_t scheduled_in_ns, scheduled_out_ns;
    uint8_t block_reason;
    char source_symbol[C30E_CCTV_SOURCE_SYMBOL_MAX];
} c30e_cctv_cpu_event;

typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t sync_type, transition;
    uint64_t owner_task_id, wait_ns;
} c30e_cctv_sync_event;

typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t gpu_state;
    uint64_t device_id, queue_id, command_id, encoder_id, dispatch_id;
    char pipeline_label[C30E_CCTV_PIPELINE_LABEL_MAX];
    uint64_t pipeline_hash;
    uint32_t grid_x, grid_y, grid_z;
    uint32_t threadgroup_x, threadgroup_y, threadgroup_z;
    uint64_t host_encode_ns, host_commit_ns, host_scheduled_ns;
    uint64_t gpu_start_ns, gpu_end_ns, host_completed_ns, host_consumed_ns;
    uint8_t gpu_time_valid;
    uint64_t clock_error_ns;
    uint8_t refusal_reason;
    uint64_t covered_units;
} c30e_cctv_gpu_event;

typedef struct {
    c30e_cctv_event_header hdr;
    char counter_name[C30E_CCTV_SOURCE_SYMBOL_MAX];
    uint64_t value;
    char unit[32], source[32];
    uint8_t validity;
    uint64_t sample_gap_ns;
} c30e_cctv_resource_event;

typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t tier;
    uint64_t ring_writes, ring_drops, ring_capacity;
    uint64_t completion_queue_writes, completion_queue_drops;
    uint64_t bytes_emitted, duration_ns;
    uint64_t clock_calibration_error_ns, overhead_sample_ns;
} c30e_cctv_observer_event;

typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t phase, transition;
    uint64_t forward_id, position_or_row;
} c30e_cctv_phase_event;

typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t request_class;
    uint64_t token_count, prefill_tokens, decode_tokens;
} c30e_cctv_request_event;

typedef union {
    c30e_cctv_event_header hdr;
    c30e_cctv_task_event task;
    c30e_cctv_edge_event edge;
    c30e_cctv_cpu_event cpu;
    c30e_cctv_sync_event sync;
    c30e_cctv_gpu_event gpu;
    c30e_cctv_resource_event resource;
    c30e_cctv_observer_event observer;
    c30e_cctv_phase_event phase;
    c30e_cctv_request_event request;
    uint8_t raw[C30E_CCTV_MAX_EVENT_SIZE];
} c30e_cctv_event;

/* ---- Manifest / config ---- */
typedef struct {
    uint32_t schema_version;
    char schema_string[64];
    uint8_t run_id[C30E_CCTV_RUN_ID_BYTES];
    uint8_t active_tier;
    uint32_t ring_capacity;
    uint32_t registry_slots;
    uint64_t buffer_capacity_events;
    uint64_t buffer_capacity_bytes;
    uint64_t byte_budget;
} c30e_cctv_run_manifest;

typedef struct {
    c30e_cctv_tier tier;
    uint64_t byte_budget;
    uint32_t ring_capacity;          /* power of two */
    uint32_t max_producers;          /* LIFETIME registration limit, not concurrent */
} c30e_cctv_config;

/* ---- Exact accounting ---- */
typedef struct {
    uint64_t attempted;              /* event emission attempts (reserve calls) */
    uint64_t accepted;               /* slots reserved */
    uint64_t committed;              /* slots published */
    uint64_t abandoned;              /* reserved, then dropped at retire/conflict */
    uint64_t outstanding;            /* reserved now, not yet committed */
    uint64_t dropped_capacity;       /* ring full / second outstanding reservation */
    uint64_t dropped_retired;        /* reserve on retired ring */
    uint64_t dropped_shutdown;       /* hot-path op during shutdown */
    uint64_t dropped_conflict;       /* ownership conflict / concurrent collector */
    uint64_t dropped_invalid;        /* invalid producer id */
    uint64_t dropped_admission;      /* lifetime registration limit reached */
    uint64_t dropped_allocation;     /* init allocation failure */
    uint64_t collected;              /* moved to sink by collector */
    uint64_t lost;                   /* pending explicitly discarded */
    uint64_t pending;                /* derived from ACTUAL ring occupancy */
    uint64_t registrations;          /* successful lifetime registrations */
    uint64_t registrations_attempted;/* successful + admission failures */
    uint64_t drop_epoch;             /* full-width epoch (no 8-bit truncation) */
    /* Out-of-band control/miscounts: NOT part of the event-conservation equations. */
    /* API-misuse refusals (wrong producer/collector, unauthorized commit,
     * unbind or discard). No recorder-owned ring state is modified. */
    uint64_t owner_violations;
    /* Shutdown calls that returned BUSY/INCOMPLETE and restored ACTIVE. An
     * OFF/non-initialized shutdown is a successful no-op and is NOT counted. */
    uint64_t shutdown_refusals;
} c30e_cctv_stats;

/*
 * Revised conservation equations (verified by fixtures):
 *   attempted = accepted + dropped_capacity + dropped_retired + dropped_shutdown
 *             + dropped_conflict + dropped_invalid
 *   accepted  = committed + abandoned + outstanding
 *   committed = collected + lost + pending
 *   registrations_attempted = registrations + dropped_admission
 *   drop_epoch is reported full-width; the event header carries a saturating
 *   8-bit view, so a saturated field cannot silently hide additional loss.
 * Allocation failure is an init-level event, not an attempted emission; it is
 * recorded separately in dropped_allocation.
 *
 * Loss-epoch coverage/saturation:
 *   The epoch advances once per event lost to dropped_capacity,
 *   dropped_retired, dropped_conflict, dropped_shutdown or explicit discard
 *   (lost). It does NOT advance for invalid producer ids, registration
 *   admission/allocation failures, or API-misuse refusals (owner_violations),
 *   because no recorder-owned event was lost. Stats carry the exact 64-bit
 *   count; the 8-bit header view saturates at 255 and is never interpreted as
 *   an exact count.
 *
 * Reservation cursor invariant (all abandonment paths):
 *   With no open reservation reserve_next == head; with one open reservation
 *   reserve_next == head + 1 (mod mask). Retire-with-reservation and the
 *   defensive commit-after-retire path roll the cursor back, so an abandoned
 *   slot can never be republished as a live event.
 */

/* ---- Independent event sink (caller-owned memory) ---- */
typedef struct {
    uint32_t producer_id;
    uint32_t producer_sequence;
    uint64_t payload_tag;
} c30e_cctv_expected_event;

typedef struct {
    uint32_t capacity;
    uint32_t count;
    uint64_t duplicates;
    uint64_t unexpected;
    uint64_t missing;
    c30e_cctv_event *events;         /* caller-owned copies; recorder never frees */
} c30e_cctv_sink;

int c30e_cctv_sink_init(c30e_cctv_sink *sink, uint32_t capacity);
int c30e_cctv_sink_offer(c30e_cctv_sink *sink, const c30e_cctv_event *event);
int c30e_cctv_sink_verify(const c30e_cctv_sink *sink,
                          const c30e_cctv_expected_event *expected,
                          uint32_t count);
void c30e_cctv_sink_free(c30e_cctv_sink *sink);

/* ---- Lifecycle / control ---- */
int c30e_cctv_init(const c30e_cctv_config *config);
int c30e_cctv_shutdown(void);                 /* OK / BUSY / INCOMPLETE */
bool c30e_cctv_active(c30e_cctv_tier min_tier);
c30e_cctv_tier c30e_cctv_get_tier(void);
uint64_t c30e_cctv_now_ns(void);
void c30e_cctv_new_run_id(uint8_t *out_run_id);
void c30e_cctv_new_request_id(uint8_t *out_request_id);
/* Synchronized accessors: copy under the lifecycle mutex.
 * OFF-state shutdown is a successful no-op; a refused shutdown increments
 * stats.shutdown_refusals. An event attempt while not admitting is counted in
 * stats.attempted and stats.dropped_shutdown (explicit OFF semantics). */
int c30e_cctv_get_manifest(c30e_cctv_run_manifest *out);
void c30e_cctv_get_stats(c30e_cctv_stats *out);
/* Snapshot taken immediately before successful resource destruction. */
void c30e_cctv_get_final_stats(c30e_cctv_stats *out);

/* ---- Producer ownership ---- */
int c30e_cctv_producer_register(uint32_t *out_id);
int c30e_cctv_producer_retire(uint32_t producer_id);
/* Synchronized ownership transfer: accepted only while no reservation is
 * outstanding on the ring. The caller must currently own the id. */
int c30e_cctv_producer_transfer(uint32_t producer_id, pthread_t new_owner);
c30e_cctv_event *c30e_cctv_reserve_event(uint32_t producer_id, c30e_event_family family);
int c30e_cctv_commit_event(uint32_t producer_id, c30e_cctv_event *event);
int c30e_cctv_emit_tag(uint32_t producer_id, uint64_t tag);

/* ---- Collector ownership ---- */
int c30e_cctv_collector_bind(void);
int c30e_cctv_collector_unbind(void);
bool c30e_cctv_collector_is_owner(void);
uint32_t c30e_cctv_collect(c30e_cctv_sink *sink);
int c30e_cctv_ring_discard_pending(uint32_t producer_id);

/* ---- Fixture-only allocation-failure injection (compile-gated) ----
 * Available only when the observer is compiled with C30E_CCTV_TEST_HOOKS.
 * allocation_index: 1 = first calloc (ring descriptors), 2 = second calloc
 * (event store), 0 = no injection. Never linked into production machinery. */
#ifdef C30E_CCTV_TEST_HOOKS
void c30e_cctv_test_inject_alloc_failure(unsigned allocation_index);
/* Present SHUTTING_DOWN at the commit admission of the next emit_tag call so
 * the reserve/commit shutdown interleaving is deterministic in fixtures. The
 * lifecycle is restored immediately after the commit returns. */
void c30e_cctv_test_force_shutdown_at_commit(bool enable);
/* Deterministic actual-lifecycle interleaving points. A pause is reached only
 * after the real operation succeeds in admission (reserve/collect), after a
 * real reservation has been created (emit), or after shutdown has really
 * stored SHUTTING_DOWN. These hooks do not fabricate lifecycle state. */
#define C30E_CCTV_TEST_PAUSE_RESERVE              (1u << 0)
#define C30E_CCTV_TEST_PAUSE_EMIT_BEFORE_COMMIT   (1u << 1)
#define C30E_CCTV_TEST_PAUSE_COLLECT              (1u << 2)
#define C30E_CCTV_TEST_PAUSE_SHUTDOWN             (1u << 3)
/* Inside the real drain loop, after its condition observed in-flight != 0. */
#define C30E_CCTV_TEST_PAUSE_INFLIGHT_DRAIN       (1u << 4)
void c30e_cctv_test_reset_hooks(void);
void c30e_cctv_test_arm_pause(unsigned mask);
bool c30e_cctv_test_pause_reached(unsigned bit);
void c30e_cctv_test_release_pause(unsigned bit);
bool c30e_cctv_test_shutdown_entered(void);
/* Recorded inside the real first refusal branch, before ACTIVE restoration. */
bool c30e_cctv_test_refused_inflight(void);
#endif

/* ---- Compile-/runtime-gated emission macro ---- */
#if defined(C30E_CCTV_ENABLED) && (C30E_CCTV_ENABLED != 0)
#define C30E_CCTV_COMPILE_ENABLED 1
#define C30E_CCTV_EMIT_TAG(producer_id, tag)                                  \
    do {                                                                      \
        if (c30e_cctv_active(C30E_CCTV_TIER_DETAILED)) {                      \
            (void)c30e_cctv_emit_tag((producer_id), (tag));                   \
        }                                                                     \
    } while (0)
#else
#define C30E_CCTV_COMPILE_ENABLED 0
#define C30E_CCTV_EMIT_TAG(producer_id, tag) ((void)0)
#endif

#ifdef __cplusplus
}
#endif

#endif /* C30E_CCTV_OBSERVER_H */
