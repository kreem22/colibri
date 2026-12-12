/*
 * C30e E2.2b-R2 - independent OFFLINE trace validator (hardened increment).
 *
 * Standalone consumer of copied evidence only. No recorder calls, no live
 * inspection, no authentication, no production integration. See the header for
 * scope, caller buffer obligations and the explicitly unqualified dimensions.
 *
 * Build example (no production binaries touched):
 *   clang -std=c11 -Wall -Wextra -Wno-unused-parameter -I../c \
 *     -o test_c30e_cctv_validator \
 *     ../c/c30e_cctv_validator.c tests/test_c30e_cctv_validator.c
 */

#include "c30e_cctv_validator.h"

#include <stdlib.h>
#include <string.h>
#include <limits.h>

/* ---- Stable diagnostic names ------------------------------------------------ */

const char *c30e_v_status_name(c30e_v_status s) {
    switch (s) {
        case C30E_V_OK: return "OK";
        case C30E_V_BAD_ARGUMENT: return "BAD_ARGUMENT";
        case C30E_V_LIMIT: return "LIMIT";
        case C30E_V_UNSUPPORTED: return "UNSUPPORTED";
        case C30E_V_INTERNAL: return "INTERNAL";
        default: return "UNKNOWN";
    }
}

const char *c30e_v_classification_name(c30e_v_classification c) {
    switch (c) {
        case C30E_V_INDETERMINATE: return "INDETERMINATE";
        case C30E_V_DESCRIPTIVE_INCOMPLETE: return "DESCRIPTIVE_INCOMPLETE";
        case C30E_V_COMPLETE_FOR_PROFILE: return "COMPLETE_FOR_PROFILE";
        case C30E_V_INVALID: return "INVALID";
        default: return "UNKNOWN";
    }
}

const char *c30e_v_finding_kind_name(c30e_v_finding_kind k) {
    switch (k) {
        case C30E_V_FK_NONE: return "NONE";
        case C30E_V_FK_MALFORMED_INPUT: return "MALFORMED_INPUT";
        case C30E_V_FK_TRUNCATED_RECORD: return "TRUNCATED_RECORD";
        case C30E_V_FK_UNALIGNED_RECORD: return "UNALIGNED_RECORD";
        case C30E_V_FK_EVENT_SIZE_MISMATCH: return "EVENT_SIZE_MISMATCH";
        case C30E_V_FK_UNSUPPORTED_SCHEMA: return "UNSUPPORTED_SCHEMA";
        case C30E_V_FK_UNSUPPORTED_FAMILY: return "UNSUPPORTED_FAMILY";
        case C30E_V_FK_UNSUPPORTED_SIZE: return "UNSUPPORTED_SIZE";
        case C30E_V_FK_UNSUPPORTED_PROFILE: return "UNSUPPORTED_PROFILE";
        case C30E_V_FK_RUN_MISMATCH: return "RUN_MISMATCH";
        case C30E_V_FK_CAPACITY_EXCEEDED: return "CAPACITY_EXCEEDED";
        case C30E_V_FK_DUPLICATE_KEY: return "DUPLICATE_KEY";
        case C30E_V_FK_CONFLICTING_PAYLOAD: return "CONFLICTING_PAYLOAD";
        case C30E_V_FK_ORDER_VIOLATION: return "ORDER_VIOLATION";
        case C30E_V_FK_ORDER_INDETERMINATE: return "ORDER_INDETERMINATE";
        case C30E_V_FK_SEQUENCE_GAP: return "SEQUENCE_GAP";
        case C30E_V_FK_AMBIGUOUS_WRAP: return "AMBIGUOUS_WRAP";
        case C30E_V_FK_WRAP_UNESTABLISHED: return "WRAP_UNESTABLISHED";
        case C30E_V_FK_DROP_EPOCH_UNCERTAIN: return "DROP_EPOCH_UNCERTAIN";
        case C30E_V_FK_EXPECTED_MISSING: return "EXPECTED_MISSING";
        case C30E_V_FK_EXPECTED_UNEXPECTED: return "EXPECTED_UNEXPECTED";
        case C30E_V_FK_EXPECTED_CONFLICT: return "EXPECTED_CONFLICT";
        case C30E_V_FK_DUPLICATE_EXPECTATION: return "DUPLICATE_EXPECTATION";
        case C30E_V_FK_EXPECTED_PROVENANCE_WEAK: return "EXPECTED_PROVENANCE_WEAK";
        case C30E_V_FK_MISSING_COVERAGE: return "MISSING_COVERAGE";
        case C30E_V_FK_SNAPSHOT_MISSING: return "SNAPSHOT_MISSING";
        case C30E_V_FK_SNAPSHOT_RUN_MISMATCH: return "SNAPSHOT_RUN_MISMATCH";
        case C30E_V_FK_SNAPSHOT_PROVENANCE_MISSING: return "SNAPSHOT_PROVENANCE_MISSING";
        case C30E_V_FK_SNAPSHOT_KIND_UNSPECIFIED: return "SNAPSHOT_KIND_UNSPECIFIED";
        case C30E_V_FK_SNAPSHOT_LIVE: return "SNAPSHOT_LIVE";
        case C30E_V_FK_DECLARED_LOSS: return "DECLARED_LOSS";
        case C30E_V_FK_DIMENSION_NOT_IMPLEMENTED: return "DIMENSION_NOT_IMPLEMENTED";
        case C30E_V_FK_LIMIT_EXCEEDED: return "LIMIT_EXCEEDED";
        case C30E_V_FK_INDEPENDENT_CORROBORATION_ABSENT:
            return "INDEPENDENT_CORROBORATION_ABSENT";
        case C30E_V_FK_DUPLICATE_WRAP_AMBIGUOUS: return "DUPLICATE_WRAP_AMBIGUOUS";
        case C30E_V_FK_FAMILY_PAYLOAD_TRUNCATED: return "FAMILY_PAYLOAD_TRUNCATED";
        case C30E_V_FK_PROBE_BUDGET_EXHAUSTED: return "PROBE_BUDGET_EXHAUSTED";
        case C30E_V_FK_LOSS_AGGREGATE_OVERFLOW: return "LOSS_AGGREGATE_OVERFLOW";
        case C30E_V_FK_DROP_EPOCH_EVIDENCE: return "DROP_EPOCH_EVIDENCE";
        case C30E_V_FK_SNAPSHOT_BINDING_MISSING: return "SNAPSHOT_BINDING_MISSING";
        case C30E_V_FK_MALFORMED_PROVENANCE: return "MALFORMED_PROVENANCE";
        case C30E_V_FK_UNSUPPORTED_SNAPSHOT_KIND: return "UNSUPPORTED_SNAPSHOT_KIND";
        case C30E_V_FK_REGISTRATION_EVIDENCE_ABSENT: return "REGISTRATION_EVIDENCE_ABSENT";
        case C30E_V_FK_TRACE_COMPLETION_UNQUALIFIED: return "TRACE_COMPLETION_UNQUALIFIED";
        case C30E_V_FK_WRAP_DECLARATION_CONFLICT: return "WRAP_DECLARATION_CONFLICT";
        case C30E_V_FK_EMPTY_EXPECTATIONS_CONFLICT:
            return "EMPTY_EXPECTATIONS_CONFLICT";
        default: return "UNKNOWN";
    }
}

/* ---- Family-aware structural convention ----------------------------------- */

size_t c30e_v_family_record_size(uint32_t family) {
    switch (family) {
        case C30E_EV_TASK:     return sizeof(c30e_cctv_task_event);
        case C30E_EV_EDGE:     return sizeof(c30e_cctv_edge_event);
        case C30E_EV_CPU:      return sizeof(c30e_cctv_cpu_event);
        case C30E_EV_SYNC:     return sizeof(c30e_cctv_sync_event);
        case C30E_EV_GPU:      return sizeof(c30e_cctv_gpu_event);
        case C30E_EV_RESOURCE: return sizeof(c30e_cctv_resource_event);
        case C30E_EV_OBSERVER: return sizeof(c30e_cctv_observer_event);
        case C30E_EV_PHASE:    return sizeof(c30e_cctv_phase_event);
        case C30E_EV_REQUEST:  return sizeof(c30e_cctv_request_event);
        default:               return 0; /* not in the accepted enumeration */
    }
}

/* ---- Bounded hash tables (open addressing, bounded linear probing) --------- */

typedef struct {
    uint32_t producer_id, sequence;
    size_t event_index;
    uint8_t occupied, expected_seen;
} v_obs_slot;

typedef struct {
    uint32_t producer_id, sequence;
    size_t expected_index;
    uint8_t occupied;
} v_exp_slot;

typedef struct {
    uint32_t producer_id, last_seq;
    uint8_t occupied;
} v_prod_slot;

typedef struct { uint32_t pid, seq; } v_pair;

static uint64_t v_mix64(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

static size_t v_hash_id(uint32_t pid, uint32_t seq, size_t mask) {
    return (size_t)(v_mix64(((uint64_t)pid << 32) | (uint64_t)seq) & (uint64_t)mask);
}

static size_t v_hash_pid(uint32_t pid, size_t mask) {
    return (size_t)(v_mix64((uint64_t)pid + 0x243f6a8885a308d3ULL) & (uint64_t)mask);
}

static size_t v_probe_budget(size_t n) {
    return n < (size_t)C30E_V_MAX_PROBE ? n : (size_t)C30E_V_MAX_PROBE;
}

static int v_pow2_at_least(size_t need, size_t *out) {
    size_t p = 16;
    if (need <= 16) { *out = 16; return 0; }
    while (p < need) {
        if (p > SIZE_MAX / 2) return -1;
        p *= 2;
    }
    *out = p;
    return 0;
}

static int v_pair_cmp(const void *a, const void *b) {
    const v_pair *x = (const v_pair *)a, *y = (const v_pair *)b;
    if (x->pid != y->pid) return x->pid < y->pid ? -1 : 1;
    if (x->seq != y->seq) return x->seq < y->seq ? -1 : 1;
    return 0;
}

static int v_add_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (b > UINT64_MAX - a) return -1;
    *out = a + b;
    return 0;
}

static int v_mul_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (a != 0 && b > UINT64_MAX / a) return -1;
    *out = a * b;
    return 0;
}

/* ---- Bounded probe helpers: 0 = fresh, 1 = found, -1 = budget exhausted ---- */

static int v_obs_insert(v_obs_slot *t, size_t n, size_t mask, uint32_t pid,
                        uint32_t seq, size_t idx, size_t *slot_out) {
    size_t pos = v_hash_id(pid, seq, mask), budget = v_probe_budget(n);
    for (size_t k = 0; k < budget; k++) {
        v_obs_slot *s = &t[(pos + k) & mask];
        if (!s->occupied) {
            s->occupied = 1; s->producer_id = pid; s->sequence = seq;
            s->event_index = idx; s->expected_seen = 0;
            return 0;
        }
        if (s->producer_id == pid && s->sequence == seq) {
            *slot_out = s->event_index; /* event index, not table offset */
            return 1;
        }
    }
    return -1;
}

static int v_obs_find(v_obs_slot *t, size_t n, size_t mask, uint32_t pid,
                      uint32_t seq, size_t *slot_out) {
    size_t pos = v_hash_id(pid, seq, mask), budget = v_probe_budget(n);
    for (size_t k = 0; k < budget; k++) {
        v_obs_slot *s = &t[(pos + k) & mask];
        if (!s->occupied) return 1; /* probe ends: identity absent */
        if (s->producer_id == pid && s->sequence == seq) {
            *slot_out = (size_t)(s - t);
            return 0;
        }
    }
    return -1; /* budget exhausted: presence is UNKNOWN, not absent */
}

static int v_exp_insert(v_exp_slot *t, size_t n, size_t mask, uint32_t pid,
                        uint32_t seq, size_t idx, size_t *slot_out) {
    size_t pos = v_hash_id(pid, seq, mask), budget = v_probe_budget(n);
    for (size_t k = 0; k < budget; k++) {
        v_exp_slot *s = &t[(pos + k) & mask];
        if (!s->occupied) {
            s->occupied = 1; s->producer_id = pid; s->sequence = seq;
            s->expected_index = idx;
            return 0;
        }
        if (s->producer_id == pid && s->sequence == seq) {
            *slot_out = s->expected_index; /* expectation index, not table offset */
            return 1;
        }
    }
    return -1;
}

static int v_prod_touch(v_prod_slot *t, size_t n, size_t mask, uint32_t pid,
                        uint32_t seq, uint32_t *last_out) {
    size_t pos = v_hash_pid(pid, mask), budget = v_probe_budget(n);
    for (size_t k = 0; k < budget; k++) {
        v_prod_slot *s = &t[(pos + k) & mask];
        if (!s->occupied) {
            s->occupied = 1; s->producer_id = pid; s->last_seq = seq;
            return 0;
        }
        if (s->producer_id == pid) {
            *last_out = s->last_seq;
            s->last_seq = seq;
            return 1;
        }
    }
    return -1;
}

/* ---- Aligned, bounded record copies and field-wise payload comparison ------
 * Raw bytes are never typed-dereferenced. A bounded memcpy fills an aligned
 * local union; only named semantic fields (and fixed text arrays) are compared,
 * so C padding and unused tail bytes never constitute a payload difference. */

static int v_copy_event(const c30e_v_event_view *view, c30e_cctv_event *out) {
    size_t n;
    if (view->bytes == NULL || view->length < sizeof(c30e_cctv_event_header))
        return -1;
    n = view->length < sizeof(*out) ? view->length : sizeof(*out);
    memset(out, 0, sizeof(*out));
    memcpy(out, view->bytes, n);
    return 0;
}

static int v_hdr_equal(const c30e_cctv_event_header *a,
                       const c30e_cctv_event_header *b) {
    return a->schema_version == b->schema_version &&
           a->event_family == b->event_family &&
           a->event_size == b->event_size &&
           a->timestamp_ns == b->timestamp_ns &&
           a->clock_domain == b->clock_domain &&
           a->observation_grade == b->observation_grade &&
           a->validity_flags == b->validity_flags &&
           a->drop_epoch == b->drop_epoch &&
           a->forward_id == b->forward_id &&
           a->layer == b->layer &&
           a->phase == b->phase &&
           a->task_id == b->task_id &&
           a->parent_task_id == b->parent_task_id &&
           memcmp(a->run_id, b->run_id, sizeof(a->run_id)) == 0 &&
           memcmp(a->request_id, b->request_id, sizeof(a->request_id)) == 0;
}

static int v_payload_equal(uint32_t family, const c30e_cctv_event *a,
                           const c30e_cctv_event *b) {
    if (!v_hdr_equal(&a->hdr, &b->hdr)) return 0;
    switch (family) {
        case C30E_EV_TASK:
            return a->task.task_state == b->task.task_state &&
                   a->task.work_units == b->task.work_units &&
                   a->task.work_rows == b->task.work_rows &&
                   a->task.elapsed_ns == b->task.elapsed_ns &&
                   a->task.scheduled_cpu_ns == b->task.scheduled_cpu_ns &&
                   a->task.block_reason == b->task.block_reason &&
                   a->task.omp_worker_id == b->task.omp_worker_id &&
                   a->task.os_tid == b->task.os_tid &&
                   memcmp(a->task.source_symbol, b->task.source_symbol,
                          sizeof(a->task.source_symbol)) == 0;
        case C30E_EV_EDGE:
            return a->edge.predecessor_task_id == b->edge.predecessor_task_id &&
                   a->edge.successor_task_id == b->edge.successor_task_id &&
                   a->edge.edge_type == b->edge.edge_type &&
                   a->edge.observed == b->edge.observed &&
                   memcmp(a->edge.source_rule, b->edge.source_rule,
                          sizeof(a->edge.source_rule)) == 0;
        case C30E_EV_CPU:
            return a->cpu.omp_team_size == b->cpu.omp_team_size &&
                   a->cpu.omp_worker_id == b->cpu.omp_worker_id &&
                   a->cpu.os_tid == b->cpu.os_tid &&
                   a->cpu.scheduled_in_ns == b->cpu.scheduled_in_ns &&
                   a->cpu.scheduled_out_ns == b->cpu.scheduled_out_ns &&
                   a->cpu.block_reason == b->cpu.block_reason &&
                   memcmp(a->cpu.source_symbol, b->cpu.source_symbol,
                          sizeof(a->cpu.source_symbol)) == 0;
        case C30E_EV_SYNC:
            return a->sync.sync_type == b->sync.sync_type &&
                   a->sync.transition == b->sync.transition &&
                   a->sync.owner_task_id == b->sync.owner_task_id &&
                   a->sync.wait_ns == b->sync.wait_ns;
        case C30E_EV_GPU:
            return a->gpu.gpu_state == b->gpu.gpu_state &&
                   a->gpu.device_id == b->gpu.device_id &&
                   a->gpu.queue_id == b->gpu.queue_id &&
                   a->gpu.command_id == b->gpu.command_id &&
                   a->gpu.encoder_id == b->gpu.encoder_id &&
                   a->gpu.dispatch_id == b->gpu.dispatch_id &&
                   memcmp(a->gpu.pipeline_label, b->gpu.pipeline_label,
                          sizeof(a->gpu.pipeline_label)) == 0 &&
                   a->gpu.pipeline_hash == b->gpu.pipeline_hash &&
                   a->gpu.grid_x == b->gpu.grid_x &&
                   a->gpu.grid_y == b->gpu.grid_y &&
                   a->gpu.grid_z == b->gpu.grid_z &&
                   a->gpu.threadgroup_x == b->gpu.threadgroup_x &&
                   a->gpu.threadgroup_y == b->gpu.threadgroup_y &&
                   a->gpu.threadgroup_z == b->gpu.threadgroup_z &&
                   a->gpu.host_encode_ns == b->gpu.host_encode_ns &&
                   a->gpu.host_commit_ns == b->gpu.host_commit_ns &&
                   a->gpu.host_scheduled_ns == b->gpu.host_scheduled_ns &&
                   a->gpu.gpu_start_ns == b->gpu.gpu_start_ns &&
                   a->gpu.gpu_end_ns == b->gpu.gpu_end_ns &&
                   a->gpu.host_completed_ns == b->gpu.host_completed_ns &&
                   a->gpu.host_consumed_ns == b->gpu.host_consumed_ns &&
                   a->gpu.gpu_time_valid == b->gpu.gpu_time_valid &&
                   a->gpu.clock_error_ns == b->gpu.clock_error_ns &&
                   a->gpu.refusal_reason == b->gpu.refusal_reason &&
                   a->gpu.covered_units == b->gpu.covered_units;
        case C30E_EV_RESOURCE:
            return a->resource.value == b->resource.value &&
                   a->resource.validity == b->resource.validity &&
                   a->resource.sample_gap_ns == b->resource.sample_gap_ns &&
                   memcmp(a->resource.counter_name, b->resource.counter_name,
                          sizeof(a->resource.counter_name)) == 0 &&
                   memcmp(a->resource.unit, b->resource.unit,
                          sizeof(a->resource.unit)) == 0 &&
                   memcmp(a->resource.source, b->resource.source,
                          sizeof(a->resource.source)) == 0;
        case C30E_EV_OBSERVER:
            return a->observer.tier == b->observer.tier &&
                   a->observer.ring_writes == b->observer.ring_writes &&
                   a->observer.ring_drops == b->observer.ring_drops &&
                   a->observer.ring_capacity == b->observer.ring_capacity &&
                   a->observer.completion_queue_writes ==
                       b->observer.completion_queue_writes &&
                   a->observer.completion_queue_drops ==
                       b->observer.completion_queue_drops &&
                   a->observer.bytes_emitted == b->observer.bytes_emitted &&
                   a->observer.duration_ns == b->observer.duration_ns &&
                   a->observer.clock_calibration_error_ns ==
                       b->observer.clock_calibration_error_ns &&
                   a->observer.overhead_sample_ns == b->observer.overhead_sample_ns;
        case C30E_EV_PHASE:
            return a->phase.phase == b->phase.phase &&
                   a->phase.transition == b->phase.transition &&
                   a->phase.forward_id == b->phase.forward_id &&
                   a->phase.position_or_row == b->phase.position_or_row;
        case C30E_EV_REQUEST:
            return a->request.request_class == b->request.request_class &&
                   a->request.token_count == b->request.token_count &&
                   a->request.prefill_tokens == b->request.prefill_tokens &&
                   a->request.decode_tokens == b->request.decode_tokens;
        default:
            return 0;
    }
}

/* ---- Finding emission and classification ----------------------------------- */

typedef struct {
    c30e_v_report *rep;
    int decisive, incomplete, uncertain, dim_bad;
    int loss_unqualified; /* loss evidence without exact accounting */
    int interrupted;      /* a bounded probe or resource limit cut evaluation short */
} v_ctx;

/* Findings that qualify a specific dimension through loss_unqualified, global
 * completion state, or an out-of-band observation rather than a generic
 * implemented-dimension failure. */
static int v_is_dim_finding(uint32_t k) {
    switch (k) {
        case C30E_V_FK_DIMENSION_NOT_IMPLEMENTED:
        case C30E_V_FK_TRACE_COMPLETION_UNQUALIFIED:
        case C30E_V_FK_INDEPENDENT_CORROBORATION_ABSENT:
        case C30E_V_FK_REGISTRATION_EVIDENCE_ABSENT:
        case C30E_V_FK_DROP_EPOCH_EVIDENCE:
        case C30E_V_FK_DROP_EPOCH_UNCERTAIN:
        case C30E_V_FK_LOSS_AGGREGATE_OVERFLOW:
            return 0;
        default:
            return 1;
    }
}

/* Explicitly unqualified dimensions, restricted to the defined set. */
static uint32_t v_unqualified_mask(const v_ctx *ctx) {
    uint32_t m = C30E_V_UNIMPLEMENTED_DIMENSIONS;
    if (ctx->dim_bad || ctx->interrupted)
        m |= C30E_V_IMPLEMENTED_DIMENSIONS;
    if (ctx->loss_unqualified)
        m |= C30E_V_DIM_LOSS;
    return m & C30E_V_ALL_DEFINED_DIMENSIONS;
}

static void v_reset_report(c30e_v_report *r) {
    c30e_v_finding *findings = r->findings;
    size_t cap = r->findings_capacity;
    memset(r, 0, sizeof(*r));
    r->findings = findings;             /* caller-owned; never reallocated */
    r->findings_capacity = cap;
    r->classification = C30E_V_INDETERMINATE;
    r->analysis_eligibility = C30E_V_ELIG_UNKNOWN;
    r->unqualified_dimensions = C30E_V_ALL_DEFINED_DIMENSIONS;
    /* completeness_established stays 0: only positive evidence can set it. */
}

static void v_add(v_ctx *ctx, c30e_v_finding_kind kind, c30e_v_severity sev,
                  c30e_v_basis basis, size_t index, uint32_t pid, uint32_t seq,
                  uint64_t task_id, uint64_t detail) {
    c30e_v_report *r = ctx->rep;
    size_t cap = r->findings_capacity;

    if (sev == C30E_V_SEV_ERROR) ctx->decisive = 1;
    if (sev != C30E_V_SEV_INFO && v_is_dim_finding((uint32_t)kind))
        ctx->dim_bad = 1;
    switch (kind) {
        case C30E_V_FK_DROP_EPOCH_EVIDENCE:
        case C30E_V_FK_DROP_EPOCH_UNCERTAIN:
        case C30E_V_FK_LOSS_AGGREGATE_OVERFLOW:
            ctx->loss_unqualified = 1; /* loss activity, no exact category/count */
            break;
        default:
            break;
    }
    switch (kind) {
        case C30E_V_FK_EXPECTED_MISSING:
        case C30E_V_FK_DECLARED_LOSS:
        case C30E_V_FK_EXPECTED_UNEXPECTED:
            ctx->incomplete = 1;
            break;
        case C30E_V_FK_ORDER_INDETERMINATE:
        case C30E_V_FK_SEQUENCE_GAP:
        case C30E_V_FK_AMBIGUOUS_WRAP:
        case C30E_V_FK_WRAP_UNESTABLISHED:
        case C30E_V_FK_DROP_EPOCH_UNCERTAIN:
        case C30E_V_FK_DROP_EPOCH_EVIDENCE:
        case C30E_V_FK_EMPTY_EXPECTATIONS_CONFLICT:
        case C30E_V_FK_DUPLICATE_WRAP_AMBIGUOUS:
        case C30E_V_FK_EXPECTED_CONFLICT:
        case C30E_V_FK_DUPLICATE_EXPECTATION:
        case C30E_V_FK_EXPECTED_PROVENANCE_WEAK:
        case C30E_V_FK_MISSING_COVERAGE:
        case C30E_V_FK_SNAPSHOT_MISSING:
        case C30E_V_FK_SNAPSHOT_PROVENANCE_MISSING:
        case C30E_V_FK_SNAPSHOT_KIND_UNSPECIFIED:
        case C30E_V_FK_SNAPSHOT_LIVE:
        case C30E_V_FK_SNAPSHOT_BINDING_MISSING:
        case C30E_V_FK_WRAP_DECLARATION_CONFLICT:
        case C30E_V_FK_DIMENSION_NOT_IMPLEMENTED:
        case C30E_V_FK_LIMIT_EXCEEDED:
        case C30E_V_FK_PROBE_BUDGET_EXHAUSTED:
        case C30E_V_FK_UNALIGNED_RECORD:
            ctx->uncertain = 1;
            break;
        default:
            break;
    }

    if (r->findings_total == SIZE_MAX) { r->findings_truncated = 1; return; }
    r->findings_total++;
    if (cap > C30E_V_MAX_FINDINGS_RETAINED) cap = C30E_V_MAX_FINDINGS_RETAINED;
    if (r->findings != NULL && r->findings_written < cap) {
        c30e_v_finding *f = &r->findings[r->findings_written++];
        f->kind = (uint32_t)kind;
        f->severity = (uint32_t)sev;
        f->basis = (uint32_t)basis;
        f->event_index = index;
        f->producer_id = pid;
        f->producer_sequence = seq;
        f->task_id = task_id;
        f->detail = detail;
    } else {
        r->findings_truncated = 1;
    }
}

static void v_finalize(v_ctx *ctx) {
    c30e_v_report *r = ctx->rep;
    r->implemented_dimensions_valid =
        (uint8_t)(ctx->dim_bad == 0 && ctx->loss_unqualified == 0 &&
                  !ctx->interrupted &&
                  r->dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS &&
                  !r->findings_truncated);
    r->unqualified_dimensions = v_unqualified_mask(ctx);
    if (r->dimensions_evaluated != C30E_V_IMPLEMENTED_DIMENSIONS ||
        r->findings_truncated)
        r->unqualified_dimensions |= C30E_V_IMPLEMENTED_DIMENSIONS;
    if (ctx->decisive) {
        r->classification = C30E_V_INVALID;
    } else if (ctx->incomplete) {
        r->classification = C30E_V_DESCRIPTIVE_INCOMPLETE;
    } else if (ctx->uncertain || r->findings_truncated) {
        r->classification = C30E_V_INDETERMINATE;
    } else if (r->completeness_established && r->api_status == C30E_V_OK) {
        r->classification = C30E_V_COMPLETE_FOR_PROFILE;
    } else {
        r->classification = C30E_V_INDETERMINATE;
    }
}

/* ---- Validation ------------------------------------------------------------ */

c30e_v_status c30e_v_validate(const c30e_v_input *in, c30e_v_report *report) {
    v_ctx ctx;
    const c30e_v_profile *p;
    const c30e_v_provenance *prov;
    c30e_v_status status = C30E_V_OK;
    v_obs_slot *obs = NULL;
    v_exp_slot *exp = NULL;
    v_prod_slot *pstate = NULL;
    v_pair *pairs = NULL;
    size_t obs_n = 0, exp_n = 0, pstate_n = 0, mask_obs, mask_exp, mask_pstate;
    size_t npairs = 0;
    uint64_t scratch = 0, bytes_total = 0;
    int have_prov = 0, provenance_usable = 0, prov_flags_valid = 0;
    int prov_snapshot_supported = 0, prov_run_ok = 0, prov_source_ok = 0;
    int order_guaranteed = 0, no_wrap_evidence = 0;
    int expectations_present = 0, expectations_independent = 0;
    int expectations_declared = 0, empty_declared = 0;
    int stats_present = 0, stats_run_ok = 0, snapshot_final = 0;
    int source_source_id_nonzero = 0;

    if (report == NULL) return C30E_V_BAD_ARGUMENT;
    v_reset_report(report);
    report->api_status = C30E_V_BAD_ARGUMENT;
    ctx.rep = report;
    ctx.decisive = ctx.incomplete = ctx.uncertain = ctx.dim_bad = 0;
    ctx.loss_unqualified = 0;
    ctx.interrupted = 0;

    if (in == NULL) return C30E_V_BAD_ARGUMENT;
    if (in->contract_version != C30E_V_CONTRACT_VERSION) return C30E_V_BAD_ARGUMENT;
    if (in->profile == NULL || in->profile_length != sizeof(*in->profile))
        return C30E_V_BAD_ARGUMENT;
    if (in->manifest == NULL || in->manifest_length != sizeof(*in->manifest))
        return C30E_V_BAD_ARGUMENT;
    if (in->event_count != 0 && in->events == NULL) return C30E_V_BAD_ARGUMENT;
    if (in->expected_count != 0 && in->expected == NULL) return C30E_V_BAD_ARGUMENT;
    if (in->stats != NULL && in->stats_length != sizeof(*in->stats))
        return C30E_V_BAD_ARGUMENT;
    if (in->provenance != NULL &&
        in->provenance_length != sizeof(*in->provenance))
        return C30E_V_BAD_ARGUMENT;
    if (in->stats_run_id != NULL &&
        in->stats_run_id_length != C30E_CCTV_RUN_ID_BYTES)
        return C30E_V_BAD_ARGUMENT;

    if (in->event_count > C30E_V_MAX_EVENTS ||
        in->expected_count > C30E_V_MAX_EXPECTED) {
        v_add(&ctx, C30E_V_FK_LIMIT_EXCEEDED, C30E_V_SEV_WARNING,
              C30E_V_BASIS_INFERENCE, SIZE_MAX, 0, 0, 0,
              in->event_count > C30E_V_MAX_EVENTS ? in->event_count
                                                  : in->expected_count);
        report->api_status = status = C30E_V_LIMIT;
        v_finalize(&ctx);
        return status;
    }

    p = in->profile;
    if (p->version != C30E_V_PROFILE_VERSION ||
        p->schema_version == 0 || p->supported_family_mask == 0 ||
        (p->wrap_policy != C30E_V_WRAP_UNKNOWN &&
         p->wrap_policy != C30E_V_WRAP_NONWRAPPING_SCOPE) ||
        p->require_expectations > 1 || p->require_snapshot > 1 ||
         p->expectations_complete > 1 ||
         (p->required_dimensions & ~C30E_V_ALL_DEFINED_DIMENSIONS) != 0) {
        v_add(&ctx, C30E_V_FK_UNSUPPORTED_PROFILE, C30E_V_SEV_ERROR,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, p->version);
        report->api_status = status = C30E_V_BAD_ARGUMENT;
        v_finalize(&ctx);
        return status;
    }

    /* ---- Provenance validation: scope and flag well-formedness ------------- */
    prov = in->provenance;
    have_prov = (prov != NULL && prov->version == C30E_V_PROVENANCE_VERSION);
    if (prov == NULL || !have_prov)
        v_add(&ctx, C30E_V_FK_SNAPSHOT_PROVENANCE_MISSING, C30E_V_SEV_WARNING,
              C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0,
              prov != NULL ? prov->version : 0);
    if (have_prov) {
        prov_flags_valid =
            prov->expectations_independent <= 1 && prov->order_guaranteed <= 1 &&
            prov->no_wrap_certified <= 1 && prov->aggregate_count_trusted <= 1 &&
            prov->empty_expectations_declared <= 1;
        if (!prov_flags_valid)
            v_add(&ctx, C30E_V_FK_MALFORMED_PROVENANCE, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
        prov_snapshot_supported = prov->snapshot_kind <= C30E_V_SNAPSHOT_LIVE;
        if (!prov_snapshot_supported) {
            v_add(&ctx, C30E_V_FK_UNSUPPORTED_SNAPSHOT_KIND, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0,
                  prov->snapshot_kind);
            status = C30E_V_UNSUPPORTED;
        }
        prov_run_ok = memcmp(prov->run_id, p->run_id, sizeof(p->run_id)) == 0;
        if (!prov_run_ok)
            v_add(&ctx, C30E_V_FK_RUN_MISMATCH, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
        for (size_t i = 0; i < sizeof(prov->source_id); i++)
            source_source_id_nonzero |= prov->source_id[i] != 0;
        prov_source_ok = source_source_id_nonzero;
        provenance_usable = prov_flags_valid && prov_snapshot_supported &&
                            prov_run_ok && prov_source_ok;
        if (!provenance_usable)
            v_add(&ctx, C30E_V_FK_SNAPSHOT_PROVENANCE_MISSING, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
    }
    /* Assertions are honored only with well-formed, run-bound provenance. */
    order_guaranteed = provenance_usable && prov->order_guaranteed != 0;
    expectations_independent =
        provenance_usable && prov->expectations_independent != 0;
    if (!order_guaranteed)
        v_add(&ctx, C30E_V_FK_ORDER_INDETERMINATE, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
    snapshot_final = provenance_usable &&
                     (prov->snapshot_kind == C30E_V_SNAPSHOT_FINAL ||
                      prov->snapshot_kind == C30E_V_SNAPSHOT_QUIESCENT);

    /* ---- Manifest schema, bounds and run binding --------------------------- */
    if (in->manifest->schema_version != p->schema_version ||
        in->manifest->schema_version != C30E_CCTV_SCHEMA_VERSION ||
        strncmp(in->manifest->schema_string, C30E_CCTV_SCHEMA_STRING,
                sizeof(in->manifest->schema_string)) != 0) {
        v_add(&ctx, C30E_V_FK_UNSUPPORTED_SCHEMA, C30E_V_SEV_ERROR,
              C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0,
              in->manifest->schema_version);
        status = C30E_V_UNSUPPORTED;
    }
    if (memcmp(in->manifest->run_id, p->run_id, sizeof(p->run_id)) != 0)
        v_add(&ctx, C30E_V_FK_RUN_MISMATCH, C30E_V_SEV_ERROR,
              C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0, 0);
    {
        const c30e_cctv_run_manifest *m = in->manifest;
        int pow2 = m->ring_capacity != 0 &&
                   (m->ring_capacity & (m->ring_capacity - 1)) == 0;
        int bad = 0;
        uint64_t expect_events = 0, min_bytes = 0;
        if (!pow2 || m->ring_capacity < C30E_CCTV_RING_MIN_CAPACITY ||
            m->ring_capacity > C30E_CCTV_RING_MAX_CAPACITY ||
            m->registry_slots == 0 ||
            m->registry_slots > C30E_CCTV_MAX_PRODUCERS_HARD)
            bad = 1;
        /* Accepted recorder semantics: aggregate event capacity is
         * registry_slots * ring_capacity. Checked arithmetic; the PER-RING
         * maximum is not a limit on the aggregate. */
        if (v_mul_u64(m->registry_slots, m->ring_capacity, &expect_events) != 0 ||
            m->buffer_capacity_events != expect_events)
            bad = 1;
        /* byte_budget is configurable: the default is not a universal hard
         * byte maximum. The event store needs at least
         * buffer_capacity_events * MAX_EVENT_SIZE bytes, and the recorder
         * never allocates beyond its configured budget. No private recorder
         * metadata (e.g. ring descriptor size) is assumed or required. */
        if (m->byte_budget == 0 || m->buffer_capacity_bytes == 0 ||
            v_mul_u64(m->buffer_capacity_events, C30E_CCTV_MAX_EVENT_SIZE,
                      &min_bytes) != 0 ||
            m->buffer_capacity_bytes < min_bytes ||
            m->buffer_capacity_bytes > m->byte_budget)
            bad = 1;
        if (bad)
            v_add(&ctx, C30E_V_FK_MALFORMED_INPUT, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0,
                  m->buffer_capacity_events);
    }
    /* Registration is not independently evidenced here; only the declared
     * registry bound is checked against producer ids below. */
    v_add(&ctx, C30E_V_FK_REGISTRATION_EVIDENCE_ABSENT, C30E_V_SEV_INFO,
          C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);

    {
        uint32_t missing = p->required_dimensions & ~C30E_V_IMPLEMENTED_DIMENSIONS;
        if (missing)
            v_add(&ctx, C30E_V_FK_DIMENSION_NOT_IMPLEMENTED, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, missing);
    }
    report->analysis_eligibility = C30E_V_ELIG_UNKNOWN;
    report->independent_corroboration = 0;
    v_add(&ctx, C30E_V_FK_INDEPENDENT_CORROBORATION_ABSENT, C30E_V_SEV_INFO,
          C30E_V_BASIS_INFERENCE, SIZE_MAX, 0, 0, 0, 0);

    stats_present = in->stats != NULL;
    stats_run_ok = stats_present && in->stats_run_id != NULL &&
                   memcmp(in->stats_run_id, p->run_id,
                          C30E_CCTV_RUN_ID_BYTES) == 0;

    /* ---- Wrap: required policy is separate from evidence that wrap did not
     * occur. A trusted aggregate accepted count within the 32-bit range gives
     * a conservative per-producer upper bound; an aggregate above the range
     * does NOT prove any individual producer wrapped. ----------------------- */
    if (provenance_usable && prov->no_wrap_certified)
        no_wrap_evidence = 1;
    /* A trusted aggregate accepted count within the 32-bit sequence range is
     * a conservative per-producer upper bound and establishes nonwrapping on
     * its own. An aggregate ABOVE that range is inconclusive about any
     * individual producer: it neither proves wrap nor inherently contradicts
     * a separate, run-bound nonwrapping assertion. It is not treated as a
     * declaration conflict. Absent both kinds of evidence, wrap is unknown. */
    if (stats_present && stats_run_ok && snapshot_final &&
        prov->aggregate_count_trusted &&
        in->stats->accepted <= (uint64_t)UINT32_MAX + 1u)
        no_wrap_evidence = 1;
    if (!no_wrap_evidence)
        v_add(&ctx, C30E_V_FK_WRAP_UNESTABLISHED, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);

    /* ---- Allocate bounded work tables before any indexing. ---------------- */
    if (v_pow2_at_least(in->event_count * 2, &obs_n) != 0 ||
        v_pow2_at_least(in->expected_count * 2, &exp_n) != 0 ||
        v_pow2_at_least(in->event_count * 2, &pstate_n) != 0)
        goto limit;
    if ((uint64_t)obs_n * sizeof(*obs) > C30E_V_MAX_SCRATCH_BYTES ||
        (uint64_t)exp_n * sizeof(*exp) > C30E_V_MAX_SCRATCH_BYTES ||
        (uint64_t)pstate_n * sizeof(*pstate) > C30E_V_MAX_SCRATCH_BYTES ||
        (uint64_t)in->event_count * sizeof(*pairs) > C30E_V_MAX_SCRATCH_BYTES)
        goto limit;
    scratch = (uint64_t)obs_n * sizeof(*obs) + (uint64_t)exp_n * sizeof(*exp) +
              (uint64_t)pstate_n * sizeof(*pstate) +
              (uint64_t)in->event_count * sizeof(*pairs);
    if (scratch > C30E_V_MAX_SCRATCH_BYTES) goto limit;

    obs = (v_obs_slot *)calloc(obs_n, sizeof(*obs));
    pstate = (v_prod_slot *)calloc(pstate_n, sizeof(*pstate));
    if (exp_n != 0) exp = (v_exp_slot *)calloc(exp_n, sizeof(*exp));
    if (in->event_count != 0) pairs = (v_pair *)calloc(in->event_count, sizeof(*pairs));
    if (obs == NULL || pstate == NULL ||
        (exp_n != 0 && exp == NULL) ||
        (in->event_count != 0 && pairs == NULL))
        goto limit;
    mask_obs = obs_n - 1;
    mask_exp = exp_n - 1;
    mask_pstate = pstate_n - 1;

    /* ---- Pass 1: record validation, identity indexing, order checks ------- */
    for (size_t i = 0; i < in->event_count; i++) {
        const c30e_v_event_view *view = &in->events[i];
        c30e_cctv_event_header hdr;
        size_t fam_size, slot = 0;

        if (view->bytes == NULL || view->length < sizeof(hdr)) {
            v_add(&ctx, C30E_V_FK_TRUNCATED_RECORD, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_OBSERVED, i, 0, 0, 0, view->length);
            continue;
        }
        if ((uintptr_t)view->bytes % _Alignof(uint64_t) != 0)
            v_add(&ctx, C30E_V_FK_UNALIGNED_RECORD, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_OBSERVED, i, 0, 0, 0, 0);
        if (view->length > C30E_CCTV_MAX_EVENT_SIZE) {
            v_add(&ctx, C30E_V_FK_EVENT_SIZE_MISMATCH, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_OBSERVED, i, 0, 0, 0, view->length);
            continue;
        }
        memcpy(&hdr, view->bytes, sizeof(hdr)); /* aligned local copy */

        if (hdr.schema_version != p->schema_version) {
            v_add(&ctx, C30E_V_FK_UNSUPPORTED_SCHEMA, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                  hdr.producer_sequence, hdr.task_id, hdr.schema_version);
            status = C30E_V_UNSUPPORTED;
            continue;
        }
        if (hdr.event_size < sizeof(hdr) ||
            hdr.event_size > C30E_CCTV_MAX_EVENT_SIZE) {
            v_add(&ctx, hdr.event_size > C30E_CCTV_MAX_EVENT_SIZE
                            ? C30E_V_FK_UNSUPPORTED_SIZE
                            : C30E_V_FK_EVENT_SIZE_MISMATCH,
                  C30E_V_SEV_ERROR, C30E_V_BASIS_OBSERVED, i,
                  hdr.producer_id, hdr.producer_sequence, hdr.task_id,
                  hdr.event_size);
            if (hdr.event_size > C30E_CCTV_MAX_EVENT_SIZE)
                status = C30E_V_UNSUPPORTED;
            continue;
        }
        if (hdr.event_size > view->length) {
            v_add(&ctx, C30E_V_FK_TRUNCATED_RECORD, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                  hdr.producer_sequence, hdr.task_id, hdr.event_size);
            continue;
        }
        fam_size = c30e_v_family_record_size(hdr.event_family);
        if (hdr.event_family == 0 || hdr.event_family > 31 || fam_size == 0 ||
            (p->supported_family_mask & (1u << (hdr.event_family - 1))) == 0) {
            v_add(&ctx, C30E_V_FK_UNSUPPORTED_FAMILY, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                  hdr.producer_sequence, hdr.task_id, hdr.event_family);
            status = C30E_V_UNSUPPORTED;
            continue;
        }
        if (hdr.event_size < fam_size || view->length < fam_size) {
            v_add(&ctx, C30E_V_FK_FAMILY_PAYLOAD_TRUNCATED, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                  hdr.producer_sequence, hdr.task_id, fam_size);
            continue;
        }
        if (memcmp(hdr.run_id, p->run_id, sizeof(p->run_id)) != 0) {
            v_add(&ctx, C30E_V_FK_RUN_MISMATCH, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                  hdr.producer_sequence, hdr.task_id, 0);
            continue;
        }
        /* Producer identity is checked against the declared registry bound;
         * this does not assert that registration was independently observed. */
        if (hdr.producer_id >= in->manifest->registry_slots) {
            v_add(&ctx, C30E_V_FK_MALFORMED_INPUT, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                  hdr.producer_sequence, hdr.task_id,
                  in->manifest->registry_slots);
            continue;
        }

        if (view->length > UINT64_MAX - bytes_total)
            v_add(&ctx, C30E_V_FK_MALFORMED_INPUT, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                  hdr.producer_sequence, hdr.task_id, 0);
        else
            bytes_total += view->length;

        /* Run-scoped identity index; the run_id is validated constant here. */
        {
            int rc = v_obs_insert(obs, obs_n, mask_obs, hdr.producer_id,
                                  hdr.producer_sequence, i, &slot);
            if (rc < 0) goto budget_fail;
            if (rc == 1) {
                c30e_cctv_event first_ev, cur_ev;
                int cmp_ok = v_copy_event(&in->events[slot], &first_ev) == 0 &&
                             v_copy_event(view, &cur_ev) == 0;
                int conflict = cmp_ok &&
                    !v_payload_equal(hdr.event_family, &first_ev, &cur_ev);
                if (no_wrap_evidence) {
                    v_add(&ctx, C30E_V_FK_DUPLICATE_KEY, C30E_V_SEV_ERROR,
                          C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                          hdr.producer_sequence, hdr.task_id, slot);
                    if (conflict)
                        v_add(&ctx, C30E_V_FK_CONFLICTING_PAYLOAD,
                              C30E_V_SEV_ERROR, C30E_V_BASIS_OBSERVED, i,
                              hdr.producer_id, hdr.producer_sequence,
                              hdr.task_id, slot);
                } else {
                    /* Repeated sequence under unresolved wrap is ambiguous:
                     * not a conclusive duplicate-publication verdict. */
                    v_add(&ctx, C30E_V_FK_DUPLICATE_WRAP_AMBIGUOUS,
                          C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, i,
                          hdr.producer_id, hdr.producer_sequence, hdr.task_id,
                          slot);
                    if (conflict)
                        v_add(&ctx, C30E_V_FK_CONFLICTING_PAYLOAD,
                              C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, i,
                              hdr.producer_id, hdr.producer_sequence,
                              hdr.task_id, slot);
                }
            }
        }

        /* Per-producer order only in declared source order. */
        if (order_guaranteed) {
            uint32_t last = 0;
            int rc = v_prod_touch(pstate, pstate_n, mask_pstate,
                                  hdr.producer_id, hdr.producer_sequence, &last);
            if (rc < 0) goto budget_fail;
            if (rc == 1 && hdr.producer_sequence < last) {
                if (no_wrap_evidence)
                    v_add(&ctx, C30E_V_FK_ORDER_VIOLATION, C30E_V_SEV_ERROR,
                          C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                          hdr.producer_sequence, hdr.task_id, last);
                else
                    v_add(&ctx, C30E_V_FK_AMBIGUOUS_WRAP, C30E_V_SEV_WARNING,
                          C30E_V_BASIS_INFERENCE, i, hdr.producer_id,
                          hdr.producer_sequence, hdr.task_id, last);
            }
        }

        if (hdr.drop_epoch == UINT8_MAX)
            v_add(&ctx, C30E_V_FK_DROP_EPOCH_UNCERTAIN, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                  hdr.producer_sequence, hdr.task_id, hdr.drop_epoch);
        else if (hdr.drop_epoch != 0)
            v_add(&ctx, C30E_V_FK_DROP_EPOCH_EVIDENCE, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                  hdr.producer_sequence, hdr.task_id, hdr.drop_epoch);

        if (npairs < in->event_count) {
            pairs[npairs].pid = hdr.producer_id;
            pairs[npairs].seq = hdr.producer_sequence;
            npairs++;
        }
    }

    /* ---- Sequence gaps: sorted per producer; cause remains unknown -------- */
    if (npairs > 1) {
        qsort(pairs, npairs, sizeof(*pairs), v_pair_cmp);
        for (size_t i = 1; i < npairs; i++) {
            uint32_t pid = pairs[i].pid, prev = pairs[i - 1].seq, cur = pairs[i].seq;
            if (pid == pairs[i - 1].pid && cur > prev) {
                uint64_t gap = (uint64_t)cur - (uint64_t)prev - 1u;
                if (gap)
                    v_add(&ctx, C30E_V_FK_SEQUENCE_GAP, C30E_V_SEV_WARNING,
                          C30E_V_BASIS_INFERENCE, SIZE_MAX, pid, cur, 0, gap);
            }
        }
    }

    /* ---- Independent expectations ----------------------------------------- */
    expectations_present = in->expected_count != 0;
    empty_declared = provenance_usable && expectations_independent &&
                     p->expectations_complete && !expectations_present &&
                     prov->empty_expectations_declared != 0;
    expectations_declared = expectations_present || empty_declared;
    /* A declared independent empty set and a nonempty expectation set cannot
     * both describe the same run. Preserve the distinction between absence
     * and a known empty set without accepting a contradictory declaration. */
    if (expectations_present && provenance_usable &&
        prov->empty_expectations_declared != 0)
        v_add(&ctx, C30E_V_FK_EMPTY_EXPECTATIONS_CONFLICT, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, in->expected_count);
    if (expectations_present && !expectations_independent)
        v_add(&ctx, C30E_V_FK_EXPECTED_PROVENANCE_WEAK, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
    if (!expectations_declared)
        v_add(&ctx, C30E_V_FK_MISSING_COVERAGE, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);

    for (size_t j = 0; j < in->expected_count; j++) {
        const c30e_v_expected_event *e = &in->expected[j];
        size_t slot = 0;
        int rc = v_exp_insert(exp, exp_n, mask_exp, e->producer_id,
                              e->producer_sequence, j, &slot);
        if (rc < 0) goto budget_fail;
        if (rc == 1)
            v_add(&ctx, C30E_V_FK_DUPLICATE_EXPECTATION, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, e->producer_id,
                  e->producer_sequence, e->task_id, slot);

        rc = v_obs_find(obs, obs_n, mask_obs, e->producer_id,
                        e->producer_sequence, &slot);
        if (rc < 0) goto budget_fail;
        if (rc == 0) {
            const c30e_v_event_view *view = &in->events[obs[slot].event_index];
            obs[slot].expected_seen = 1;
            if (e->check_task_id && view->length >= sizeof(c30e_cctv_event_header)) {
                c30e_cctv_event_header eh;
                memcpy(&eh, view->bytes, sizeof(eh));
                if (eh.task_id != e->task_id)
                    v_add(&ctx, C30E_V_FK_EXPECTED_CONFLICT,
                          C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION,
                          obs[slot].event_index, e->producer_id,
                          e->producer_sequence, e->task_id, eh.task_id);
            }
        } else {
            v_add(&ctx, C30E_V_FK_EXPECTED_MISSING, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, e->producer_id,
                  e->producer_sequence, e->task_id, 0);
        }
    }

    /* Apply unexpected-event checking to every valid, complete and independent
     * expectation set, including an explicitly declared empty set. */
    if (expectations_declared && p->expectations_complete &&
        expectations_independent) {
        for (size_t i = 0; i < obs_n; i++) {
            v_obs_slot *s = &obs[i];
            if (s->occupied && !s->expected_seen)
                v_add(&ctx, C30E_V_FK_EXPECTED_UNEXPECTED, C30E_V_SEV_WARNING,
                      C30E_V_BASIS_ASSERTION, s->event_index, s->producer_id,
                      s->sequence, 0, 0);
        }
    }

    /* ---- Accounting snapshot: availability, provenance, run binding ------- */
    if (!stats_present) {
        v_add(&ctx, C30E_V_FK_SNAPSHOT_MISSING, C30E_V_SEV_WARNING,
              C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0, 0);
    } else {
        if (in->stats_run_id == NULL)
            v_add(&ctx, C30E_V_FK_SNAPSHOT_BINDING_MISSING, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
        else if (!stats_run_ok)
            v_add(&ctx, C30E_V_FK_SNAPSHOT_RUN_MISMATCH, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
        if (provenance_usable && prov->snapshot_kind == C30E_V_SNAPSHOT_LIVE)
            snapshot_final = 0;
        else if (provenance_usable &&
                 (prov->snapshot_kind == C30E_V_SNAPSHOT_FINAL ||
                  prov->snapshot_kind == C30E_V_SNAPSHOT_QUIESCENT))
            snapshot_final = 1;
        if (!provenance_usable || prov->snapshot_kind == C30E_V_SNAPSHOT_NONE)
            v_add(&ctx, C30E_V_FK_SNAPSHOT_KIND_UNSPECIFIED, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
        if (provenance_usable && prov->snapshot_kind == C30E_V_SNAPSHOT_LIVE)
            v_add(&ctx, C30E_V_FK_SNAPSHOT_LIVE, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
        if (p->require_snapshot && !snapshot_final)
            v_add(&ctx, C30E_V_FK_SNAPSHOT_MISSING, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);

        /* Checked loss aggregation; overflow is reported, never wrapped. */
        {
            const c30e_cctv_stats *s = in->stats;
            const uint64_t cats[8] = {
                s->dropped_capacity, s->dropped_retired, s->dropped_shutdown,
                s->dropped_conflict, s->dropped_invalid, s->abandoned,
                s->lost, s->dropped_admission
            };
            uint64_t loss = 0;
            int overflow = 0;
            for (size_t k = 0; k < 8; k++)
                if (v_add_u64(loss, cats[k], &loss) != 0) { overflow = 1; break; }
            if (overflow)
                v_add(&ctx, C30E_V_FK_LOSS_AGGREGATE_OVERFLOW, C30E_V_SEV_ERROR,
                      C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0, 0);
            else if (loss != 0)
                v_add(&ctx, C30E_V_FK_DECLARED_LOSS, C30E_V_SEV_WARNING,
                      C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, loss);
            /* Nonsaturated epoch evidence is loss-related activity, but it
             * supplies neither an exact category nor an exact count. It must
             * not be silently informational while loss integrity is claimed. */
            if (s->drop_epoch != 0)
                v_add(&ctx, C30E_V_FK_DROP_EPOCH_EVIDENCE, C30E_V_SEV_WARNING,
                      C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0, s->drop_epoch);
        }
    }

    report->dimensions_evaluated = C30E_V_IMPLEMENTED_DIMENSIONS;
    /* ---- Positive completeness: mandatory evidence cannot be disabled -----
     * Overall completeness additionally requires that no dimension remains
     * unqualified. Conservation and the remaining semantic dimensions are
     * unevaluated in E2.2b, so this branch cannot be taken here. Implemented-
     * dimension success is reported independently via dimensions_evaluated /
     * implemented_dimensions_valid and is not a completeness claim. */
    if (status == C30E_V_OK && !ctx.decisive && !ctx.incomplete &&
        !ctx.uncertain && !ctx.loss_unqualified && !report->findings_truncated &&
        no_wrap_evidence && order_guaranteed &&
        (p->required_dimensions & C30E_V_UNIMPLEMENTED_DIMENSIONS) == 0 &&
        expectations_declared && expectations_independent &&
        p->expectations_complete && stats_present && snapshot_final &&
        stats_run_ok && provenance_usable &&
        v_unqualified_mask(&ctx) == 0)
        report->completeness_established = 1;

    if (!report->completeness_established)
        v_add(&ctx, C30E_V_FK_TRACE_COMPLETION_UNQUALIFIED, C30E_V_SEV_INFO,
              C30E_V_BASIS_INFERENCE, SIZE_MAX, 0, 0, 0,
              v_unqualified_mask(&ctx));

    report->api_status = status;
    v_finalize(&ctx);

    free(obs); free(exp); free(pstate); free(pairs);
    return status;

budget_fail:
    ctx.interrupted = 1; /* evaluation was cut short, not merely unrequired */
    report->dimensions_interrupted = C30E_V_IMPLEMENTED_DIMENSIONS;
    v_add(&ctx, C30E_V_FK_PROBE_BUDGET_EXHAUSTED, C30E_V_SEV_WARNING,
          C30E_V_BASIS_INFERENCE, SIZE_MAX, 0, 0, 0, C30E_V_MAX_PROBE);
    /* fall through */
limit:
    ctx.interrupted = 1;
    report->dimensions_interrupted = C30E_V_IMPLEMENTED_DIMENSIONS;
    v_add(&ctx, C30E_V_FK_LIMIT_EXCEEDED, C30E_V_SEV_WARNING,
          C30E_V_BASIS_INFERENCE, SIZE_MAX, 0, 0, 0, scratch);
    /* No dimension was successfully evaluated when a limit cut work short;
     * unqualified_dimensions (via v_finalize) records the interruption. */
    report->dimensions_evaluated = 0;
    free(obs); free(exp); free(pstate); free(pairs);
    report->api_status = status = C30E_V_LIMIT;
    v_finalize(&ctx);
    return status;
}
