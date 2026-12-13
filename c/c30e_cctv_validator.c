/*
 * C30e E2.2d - independent OFFLINE relationship and temporal validator.
 *
 * Standalone consumer of copied evidence only. No recorder calls, no live
 * inspection, no authentication, no production integration. See the header for
 * scope, caller buffer obligations and the explicitly unqualified dimensions.
 * The temporal pass reuses the accepted-record boundary and never re-admits a
 * rejected record or converts inferred/unavailable observations into facts.
 *
 * Build example (no production binaries touched):
 *   clang -std=c11 -Wall -Wextra -Wno-unused-parameter -Ic \
 *     -o /tmp/test_c30e_cctv_validator tests/test_c30e_cctv_validator.c \
 *     c/c30e_cctv_validator.c c/c30e_cctv_observer.c -lm
 */

#include "c30e_cctv_validator.h"

#include <stdio.h>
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
        case C30E_V_FK_EVIDENCE_COMPLETE: return "EVIDENCE_COMPLETE";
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
        case C30E_V_FK_TASK_EXISTENCE_MISSING: return "TASK_EXISTENCE_MISSING";
        case C30E_V_FK_TASK_CONTEXT_CONFLICT: return "TASK_CONTEXT_CONFLICT";
        case C30E_V_FK_PARENT_MISSING: return "PARENT_MISSING";
        case C30E_V_FK_PARENT_AMBIGUOUS: return "PARENT_AMBIGUOUS";
        case C30E_V_FK_PARENT_CONFLICT: return "PARENT_CONFLICT";
        case C30E_V_FK_PARENT_SELF: return "PARENT_SELF";
        case C30E_V_FK_PARENT_ABSENCE_UNRESOLVED: return "PARENT_ABSENCE_UNRESOLVED";
        case C30E_V_FK_EXTERNAL_ROOT_NOT_DECLARED: return "EXTERNAL_ROOT_NOT_DECLARED";
        case C30E_V_FK_CONTAINMENT_CYCLE: return "CONTAINMENT_CYCLE";
        case C30E_V_FK_EDGE_ENDPOINT_MISSING: return "EDGE_ENDPOINT_MISSING";
        case C30E_V_FK_EDGE_ENDPOINT_AMBIGUOUS: return "EDGE_ENDPOINT_AMBIGUOUS";
        case C30E_V_FK_EDGE_SELF_LINK: return "EDGE_SELF_LINK";
        case C30E_V_FK_EDGE_CONFLICT: return "EDGE_CONFLICT";
        case C30E_V_FK_EDGE_REPEATED: return "EDGE_REPEATED";
        case C30E_V_FK_EDGE_EVIDENCE_CONFLICT: return "EDGE_EVIDENCE_CONFLICT";
        case C30E_V_FK_EDGE_CYCLE: return "EDGE_CYCLE";
        case C30E_V_FK_CROSS_SCOPE_FORBIDDEN: return "CROSS_SCOPE_FORBIDDEN";
        case C30E_V_FK_PARENT_COVERAGE_MISSING: return "PARENT_COVERAGE_MISSING";
        case C30E_V_FK_DEPENDENCY_COVERAGE_MISSING: return "DEPENDENCY_COVERAGE_MISSING";
        case C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING: return "EXPECTED_RELATIONSHIP_MISSING";
        case C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED: return "EXPECTED_RELATIONSHIP_UNEXPECTED";
        case C30E_V_FK_RELATIONSHIP_LIMIT: return "RELATIONSHIP_LIMIT";
        case C30E_V_FK_TASK_STATE_INVALID: return "TASK_STATE_INVALID";
        case C30E_V_FK_TASK_LIFECYCLE_COVERAGE_MISSING:
            return "TASK_LIFECYCLE_COVERAGE_MISSING";
        case C30E_V_FK_RELATIONSHIP_EXPECTATION_MALFORMED:
            return "RELATIONSHIP_EXPECTATION_MALFORMED";
        case C30E_V_FK_ROOT_PARENT_CONFLICT:
            return "ROOT_PARENT_CONFLICT";
        case C30E_V_FK_TASK_EXISTENCE_UNRESOLVED:
            return "TASK_EXISTENCE_UNRESOLVED";
        case C30E_V_FK_TASK_COVERAGE_MISSING:
            return "TASK_COVERAGE_MISSING";
        case C30E_V_FK_TASK_COVERAGE_UNQUALIFIED:
            return "TASK_COVERAGE_UNQUALIFIED";
        case C30E_V_FK_TASK_COVERAGE_CONFLICT:
            return "TASK_COVERAGE_CONFLICT";
        case C30E_V_FK_CLOCK_UNSUPPORTED_DOMAIN: return "CLOCK_UNSUPPORTED_DOMAIN";
        case C30E_V_FK_TIMESTAMP_UNAVAILABLE: return "TIMESTAMP_UNAVAILABLE";
        case C30E_V_FK_TIMESTAMP_VALIDITY_INVALID: return "TIMESTAMP_VALIDITY_INVALID";
        case C30E_V_FK_TIMESTAMP_VALIDITY_UNSPECIFIED: return "TIMESTAMP_VALIDITY_UNSPECIFIED";
        case C30E_V_FK_CLOCK_SCOPE_UNPROVEN: return "CLOCK_SCOPE_UNPROVEN";
        case C30E_V_FK_CLOCK_SCOPE_MISMATCH: return "CLOCK_SCOPE_MISMATCH";
        case C30E_V_FK_TEMPORAL_TASK_UNRESOLVED: return "TEMPORAL_TASK_UNRESOLVED";
        case C30E_V_FK_TEMPORAL_CONTEXT_AMBIGUOUS: return "TEMPORAL_CONTEXT_AMBIGUOUS";
        case C30E_V_FK_INTERVAL_REVERSED: return "INTERVAL_REVERSED";
        case C30E_V_FK_INTERVAL_UNCERTAIN: return "INTERVAL_UNCERTAIN";
        case C30E_V_FK_INTERVAL_INCOMPARABLE: return "INTERVAL_INCOMPARABLE";
        case C30E_V_FK_TEMPORAL_ARITHMETIC_BOUNDARY: return "TEMPORAL_ARITHMETIC_BOUNDARY";
        case C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT: return "LIFECYCLE_TEMPORAL_CONFLICT";
        case C30E_V_FK_LIFECYCLE_TEMPORAL_UNCERTAIN: return "LIFECYCLE_TEMPORAL_UNCERTAIN";
        case C30E_V_FK_TEMPORAL_COVERAGE_MISSING: return "TEMPORAL_COVERAGE_MISSING";
        case C30E_V_FK_GPU_TIMING_UNAVAILABLE: return "GPU_TIMING_UNAVAILABLE";
        case C30E_V_FK_GPU_CLOCK_ERROR_UNQUALIFIED: return "GPU_CLOCK_ERROR_UNQUALIFIED";
        case C30E_V_FK_GPU_CLOCK_ERROR_BOUND_EXCEEDED: return "GPU_CLOCK_ERROR_BOUND_EXCEEDED";
        case C30E_V_FK_GPU_LIFECYCLE_CONFLICT: return "GPU_LIFECYCLE_CONFLICT";
        case C30E_V_FK_RESERVATION_TIME_NOT_OPERATION: return "RESERVATION_TIME_NOT_OPERATION";
        case C30E_V_FK_TEMPORAL_DEPENDENCY_NO_CONSTRAINT: return "TEMPORAL_DEPENDENCY_NO_CONSTRAINT";
        case C30E_V_FK_TEMPORAL_LIMIT: return "TEMPORAL_LIMIT";
        case C30E_V_FK_TEMPORAL_PROBE_EXHAUSTED: return "TEMPORAL_PROBE_EXHAUSTED";
        case C30E_V_FK_GPU_TIMING_MALFORMED: return "GPU_TIMING_MALFORMED";
        case C30E_V_FK_GPU_STATE_INVALID: return "GPU_STATE_INVALID";
        case C30E_V_FK_GPU_STATE_UNAVAILABLE: return "GPU_STATE_UNAVAILABLE";
        case C30E_V_FK_GPU_COMMAND_IDENTITY_UNAVAILABLE:
            return "GPU_COMMAND_IDENTITY_UNAVAILABLE";
        case C30E_V_FK_GPU_COMMAND_IDENTITY_CONFLICT:
            return "GPU_COMMAND_IDENTITY_CONFLICT";
        case C30E_V_FK_CONSERVATION_BALANCED: return "CONSERVATION_BALANCED";
        case C30E_V_FK_CONSERVATION_ATTEMPTED_CONTRADICTION:
            return "CONSERVATION_ATTEMPTED_CONTRADICTION";
        case C30E_V_FK_CONSERVATION_ACCEPTED_CONTRADICTION:
            return "CONSERVATION_ACCEPTED_CONTRADICTION";
        case C30E_V_FK_CONSERVATION_COMMITTED_CONTRADICTION:
            return "CONSERVATION_COMMITTED_CONTRADICTION";
        case C30E_V_FK_CONSERVATION_REGISTRATION_CONTRADICTION:
            return "CONSERVATION_REGISTRATION_CONTRADICTION";
        case C30E_V_FK_CONSERVATION_OVERFLOW: return "CONSERVATION_OVERFLOW";
        case C30E_V_FK_CONSERVATION_UNAVAILABLE: return "CONSERVATION_UNAVAILABLE";
        case C30E_V_FK_CONSERVATION_UNQUALIFIED: return "CONSERVATION_UNQUALIFIED";
        case C30E_V_FK_RECONCILIATION_BALANCED: return "RECONCILIATION_BALANCED";
        case C30E_V_FK_RECONCILIATION_CONTRADICTION: return "RECONCILIATION_CONTRADICTION";
        case C30E_V_FK_RECONCILIATION_IDENTITY_UNPROVEN: return "RECONCILIATION_IDENTITY_UNPROVEN";
        case C30E_V_FK_RECONCILIATION_SCOPE_UNPROVEN: return "RECONCILIATION_SCOPE_UNPROVEN";
        case C30E_V_FK_FOOTAGE_SCOPE_UNKNOWN: return "FOOTAGE_SCOPE_UNKNOWN";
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

typedef struct {
    uint64_t task_id;
    uint64_t parent_task_id;
    uint64_t inferred_parent_task_id;
    size_t parent_index;
    size_t first_out;
    size_t first_in;
    size_t next_out;
    uint32_t lifecycle_seen;
    uint32_t lifecycle_inferred_seen;
    size_t context_count;
    uint8_t parent_evidence_mask;
    uint8_t existence_evidence_mask;
    uint8_t context_conflict;
    uint8_t context_uncertain;
    uint8_t parent_assigned;
    uint8_t parent_conflict;
    uint8_t inferred_parent_assigned;
    uint8_t inferred_parent_conflict;
    uint8_t external_root_declared;
} v_task_node;

typedef struct {
    uint64_t task_id;
    size_t node_index;
    uint8_t occupied;
} v_task_slot;

typedef struct {
    uint64_t task_id;
    uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES];
    uint32_t forward_id;
    size_t node_index;
    uint8_t occupied;
} v_context_slot;

typedef struct {
    size_t task_index;
    size_t source_index;
    uint64_t parent_task_id;
    uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES];
    uint32_t forward_id;
    uint8_t evidence;
    uint8_t occupied;
    uint8_t admitted;
} v_parent_observation;

typedef struct {
    size_t predecessor;
    size_t successor;
    uint32_t edge_type;
    uint8_t evidence;
    size_t next_out;
    size_t next_in;
    size_t source_index;
    uint64_t predecessor_task_id;
    uint64_t successor_task_id;
    uint8_t edge_request_id[C30E_CCTV_REQUEST_ID_BYTES];
    uint32_t edge_forward_id;
} v_dep_edge;

typedef struct {
    uint64_t predecessor;
    uint64_t successor;
    uint32_t edge_type;
    size_t edge_index;
    uint8_t evidence_mask;
    uint8_t matched_evidence_mask;
    uint8_t context_set;
    uint8_t context_conflict;
    uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES];
    uint32_t forward_id;
    uint8_t occupied;
} v_edge_slot;

/* ---- E2.2d temporal scratch types -------------------------------------------
 * All three are bounded by existing configured limits and are charged against
 * the SINGLE 64 MiB aggregate scratch ceiling. No temporal-only allowance. */
typedef struct {
    uint32_t direct_states;   /* bit (state - 1), direct authoritative only */
    uint32_t inferred_states; /* inferred observations, never authoritative */
    uint32_t producer_id;
    uint8_t producer_seen;
} v_task_time;

/* One bounded group per (run, device_id, command_id). The remaining identity
 * fields must match before state observations can be combined. */
typedef struct {
    uint64_t device_id, command_id, queue_id, encoder_id, dispatch_id;
    uint64_t task_id;
    uint32_t forward_id;
    uint16_t states_direct;
    uint16_t states_inferred;
    uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES];
    uint8_t occupied, identity_conflict;
} v_gpu_slot;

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

static size_t v_hash_task(uint64_t task_id, size_t mask) {
    return (size_t)(v_mix64(task_id ^ 0xd1b54a32d192ed03ULL) & (uint64_t)mask);
}

static size_t v_hash_edge(uint64_t pred, uint64_t succ, uint32_t type, size_t mask) {
    uint64_t x = pred ^ (succ * 0x9e3779b97f4a7c15ULL);
    x ^= (uint64_t)type * 0xd1b54a32d192ed03ULL;
    return (size_t)(v_mix64(x) & (uint64_t)mask);
}

static size_t v_hash_context(uint64_t task_id,
                             const uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES],
                             uint32_t forward_id, size_t mask) {
    uint64_t x = task_id ^ ((uint64_t)forward_id << 32);
    for (size_t i = 0; i < C30E_CCTV_REQUEST_ID_BYTES; i++)
        x = (x ^ request_id[i]) * 0x100000001b3ULL;
    return (size_t)(v_mix64(x) & (uint64_t)mask);
}

/* E2.2d: bounded GPU command grouping. Producer identity is deliberately not
 * part of the key: producer changes alone do not identify a different command
 * or a different clock. */
static size_t v_hash_gpu(uint64_t device_id, uint64_t command_id, size_t mask) {
    uint64_t x = device_id ^ (command_id * 0x9e3779b97f4a7c15ULL);
    return (size_t)(v_mix64(x) & (uint64_t)mask);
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

/* E2.2d: checked subtraction for interval differences and reported durations.
 * A reversed interval is detected without unsigned underflow. */
static int v_sub_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (a < b) return -1;
    *out = a - b;
    return 0;
}

static int v_mul_u64(uint64_t a, uint64_t b, uint64_t *out) {
    if (a != 0 && b > UINT64_MAX / a) return -1;
    *out = a * b;
    return 0;
}

static int v_scratch_add(uint64_t *total, size_t count, size_t item_size) {
    uint64_t bytes;
    if (v_mul_u64((uint64_t)count, (uint64_t)item_size, &bytes) != 0 ||
        v_add_u64(*total, bytes, total) != 0)
        return -1;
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

static int v_task_insert(v_task_slot *t, size_t n, size_t mask,
                         uint64_t task_id, size_t node_index) {
    size_t pos = v_hash_task(task_id, mask);
    size_t budget = v_probe_budget(n);
    for (size_t k = 0; k < budget; k++) {
        v_task_slot *s = &t[(pos + k) & mask];
        if (!s->occupied) {
            s->occupied = 1; s->task_id = task_id; s->node_index = node_index;
            return 0;
        }
        if (s->task_id == task_id) return 1;
    }
    return -1;
}

static int v_task_find(v_task_slot *t, size_t n, size_t mask,
                       uint64_t task_id, size_t *node_out) {
    size_t pos = v_hash_task(task_id, mask);
    size_t budget = v_probe_budget(n);
    for (size_t k = 0; k < budget; k++) {
        v_task_slot *s = &t[(pos + k) & mask];
        if (!s->occupied) return 1;
        if (s->task_id == task_id) {
            *node_out = s->node_index;
            return 0;
        }
    }
    return -1;
}

static int v_context_find(v_context_slot *t, size_t n, size_t mask,
                          uint64_t task_id,
                          const uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES],
                          uint32_t forward_id, size_t *node_out) {
    size_t pos = v_hash_context(task_id, request_id, forward_id, mask);
    size_t budget = v_probe_budget(n);
    for (size_t k = 0; k < budget; k++) {
        v_context_slot *s = &t[(pos + k) & mask];
        if (!s->occupied) return 1;
        if (s->task_id == task_id && s->forward_id == forward_id &&
            memcmp(s->request_id, request_id, C30E_CCTV_REQUEST_ID_BYTES) == 0) {
            *node_out = s->node_index;
            return 0;
        }
    }
    return -1;
}

static int v_context_insert(v_context_slot *t, size_t n, size_t mask,
                            uint64_t task_id,
                            const uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES],
                            uint32_t forward_id, size_t node_index) {
    size_t pos = v_hash_context(task_id, request_id, forward_id, mask);
    size_t budget = v_probe_budget(n);
    for (size_t k = 0; k < budget; k++) {
        v_context_slot *s = &t[(pos + k) & mask];
        if (!s->occupied) {
            s->occupied = 1;
            s->task_id = task_id;
            memcpy(s->request_id, request_id, C30E_CCTV_REQUEST_ID_BYTES);
            s->forward_id = forward_id;
            s->node_index = node_index;
            return 0;
        }
        if (s->task_id == task_id && s->forward_id == forward_id &&
            memcmp(s->request_id, request_id, C30E_CCTV_REQUEST_ID_BYTES) == 0)
            return 1;
    }
    return -1;
}

static int v_edge_insert(v_edge_slot *t, size_t n, size_t mask,
                         uint64_t pred, uint64_t succ, uint32_t type,
                         size_t edge_index, uint8_t evidence,
                         const uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES],
                         uint32_t forward_id) {
    size_t pos = v_hash_edge(pred, succ, type, mask);
    size_t budget = v_probe_budget(n);
    for (size_t k = 0; k < budget; k++) {
        v_edge_slot *s = &t[(pos + k) & mask];
        if (!s->occupied) {
            s->occupied = 1; s->predecessor = pred; s->successor = succ;
            s->edge_type = type; s->edge_index = edge_index;
            s->evidence_mask = (uint8_t)(1u << evidence);
            s->context_set = 1;
            memcpy(s->request_id, request_id, C30E_CCTV_REQUEST_ID_BYTES);
            s->forward_id = forward_id;
            return 0;
        }
        if (s->predecessor == pred && s->successor == succ &&
            s->edge_type == type) {
            uint8_t bit = (uint8_t)(1u << evidence);
            if (s->context_set &&
                (s->forward_id != forward_id ||
                 memcmp(s->request_id, request_id,
                        C30E_CCTV_REQUEST_ID_BYTES) != 0))
                s->context_conflict = 1;
            if ((s->evidence_mask & bit) != 0) return 1;
            s->evidence_mask |= bit;
            return 2;
        }
    }
    return -1;
}

static int v_edge_find(v_edge_slot *t, size_t n, size_t mask,
                       uint64_t pred, uint64_t succ, uint32_t type,
                       size_t *slot_out) {
    size_t pos = v_hash_edge(pred, succ, type, mask);
    size_t budget = v_probe_budget(n);
    for (size_t k = 0; k < budget; k++) {
        v_edge_slot *s = &t[(pos + k) & mask];
        if (!s->occupied) return 1;
        if (s->predecessor == pred && s->successor == succ &&
            s->edge_type == type) {
            *slot_out = (size_t)(s - t);
            return 0;
        }
    }
    return -1;
}

/* Returns 0 for new, 1 for matching identity, -1 for probe exhaustion,
 * -2 for absent primary identity and -3 for conflicting command identity. */
static int v_gpu_insert(v_gpu_slot *t, size_t n, size_t mask,
                        const c30e_cctv_gpu_event *g,
                        const c30e_cctv_event_header *h, size_t *slot_out) {
    size_t pos;
    size_t budget = v_probe_budget(n);
    uint16_t bit = (uint16_t)(1u << (g->gpu_state - C30E_GPU_ENCODE));
    if (g->device_id == 0 || g->command_id == 0) return -2;
    pos = v_hash_gpu(g->device_id, g->command_id, mask);
    for (size_t k = 0; k < budget; k++) {
        v_gpu_slot *s = &t[(pos + k) & mask];
        if (!s->occupied) {
            s->occupied = 1;
            s->device_id = g->device_id;
            s->command_id = g->command_id;
            s->queue_id = g->queue_id;
            s->encoder_id = g->encoder_id;
            s->dispatch_id = g->dispatch_id;
            s->task_id = h->task_id;
            s->forward_id = h->forward_id;
            memcpy(s->request_id, h->request_id, sizeof(s->request_id));
            if (h->observation_grade == C30E_GRADE_DIRECT)
                s->states_direct = bit;
            else
                s->states_inferred = bit;
            *slot_out = (size_t)(s - t);
            return 0;
        }
        if (s->device_id == g->device_id && s->command_id == g->command_id) {
            if (s->queue_id != g->queue_id ||
                s->encoder_id != g->encoder_id ||
                s->dispatch_id != g->dispatch_id ||
                s->task_id != h->task_id ||
                s->forward_id != h->forward_id ||
                memcmp(s->request_id, h->request_id,
                       sizeof(s->request_id)) != 0) {
                s->identity_conflict = 1;
                s->states_direct = 0;
                s->states_inferred = 0;
                *slot_out = (size_t)(s - t);
                return -3;
            }
            if (s->identity_conflict) {
                *slot_out = (size_t)(s - t);
                return -3;
            }
            if (h->observation_grade == C30E_GRADE_DIRECT)
                s->states_direct |= bit;
            else
                s->states_inferred |= bit;
            *slot_out = (size_t)(s - t);
            return 1;
        }
    }
    return -1;
}

static int v_edge_grade(uint8_t grade, uint8_t observed, uint8_t *evidence) {
    if (observed > 1) return -1;
    if (grade == C30E_GRADE_DIRECT && observed == 1)
        *evidence = C30E_V_EDGE_EVIDENCE_OBSERVED;
    else if (grade == C30E_GRADE_INFERRED && observed == 0)
        *evidence = C30E_V_EDGE_EVIDENCE_INFERRED;
    else if (grade == C30E_GRADE_UNAVAILABLE && observed == 0)
        *evidence = C30E_V_EDGE_EVIDENCE_UNAVAILABLE;
    else
        return -1;
    return 0;
}

static uint8_t v_task_grade(uint8_t grade) {
    if (grade == C30E_GRADE_DIRECT) return C30E_V_EDGE_EVIDENCE_OBSERVED;
    if (grade == C30E_GRADE_INFERRED) return C30E_V_EDGE_EVIDENCE_INFERRED;
    return C30E_V_EDGE_EVIDENCE_UNAVAILABLE;
}

static int v_scope_check(uint8_t policy, const v_task_node *a,
                         const v_task_node *b, v_context_slot *contexts,
                         size_t context_n, size_t context_mask,
                         const uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES],
                         uint32_t forward_id) {
    size_t ignored;
    if (policy == C30E_V_CROSS_SCOPE_PERMITTED) return 0;
    int a_has = v_context_find(contexts, context_n, context_mask, a->task_id,
                               request_id, forward_id, &ignored);
    int b_has = v_context_find(contexts, context_n, context_mask, b->task_id,
                               request_id, forward_id, &ignored);
    if (a_has < 0 || b_has < 0) return -1;
    if (policy == C30E_V_CROSS_SCOPE_FORBIDDEN &&
        (a->context_count != 1 || b->context_count != 1))
        return 2;
    return a_has == 0 && b_has == 0 ? 0 : 1;
}

static int v_dependency_cycle(v_task_node *nodes, size_t node_count,
                              v_dep_edge *edges, size_t edge_count,
                              size_t *degrees, size_t *queue,
                              uint8_t evidence_mask) {
    for (size_t i = 0; i < node_count; i++) {
        nodes[i].first_out = SIZE_MAX;
        degrees[i] = 0;
    }
    for (size_t i = 0; i < edge_count; i++) {
        v_dep_edge *e = &edges[i];
        if ((e->evidence & evidence_mask) == 0) continue;
        e->next_out = nodes[e->predecessor].first_out;
        nodes[e->predecessor].first_out = i;
        degrees[e->successor]++;
    }
    size_t qn = 0, processed = 0;
    for (size_t i = 0; i < node_count; i++)
        if (degrees[i] == 0) queue[qn++] = i;
    for (size_t q = 0; q < qn; q++) {
        size_t ni = queue[q];
        processed++;
        for (size_t ei = nodes[ni].first_out; ei != SIZE_MAX;
             ei = edges[ei].next_out) {
            size_t si = edges[ei].successor;
            if (degrees[si] > 0 && --degrees[si] == 0) queue[qn++] = si;
        }
    }
    return processed == node_count ? 0 : 1;
}

static int v_containment_cycle(v_task_node *nodes, size_t node_count,
                               size_t *degrees, size_t *queue,
                               uint8_t evidence_mask) {
    for (size_t i = 0; i < node_count; i++) {
        nodes[i].first_out = SIZE_MAX;
        degrees[i] = 0;
    }
    for (size_t child = 0; child < node_count; child++) {
        v_task_node *tn = &nodes[child];
        if (tn->parent_index == SIZE_MAX ||
            (tn->parent_evidence_mask & evidence_mask) == 0)
            continue;
        size_t parent = tn->parent_index;
        tn->next_out = nodes[parent].first_out;
        nodes[parent].first_out = child;
        degrees[child]++;
    }
    size_t qn = 0, processed = 0;
    for (size_t i = 0; i < node_count; i++)
        if (degrees[i] == 0) queue[qn++] = i;
    for (size_t q = 0; q < qn; q++) {
        size_t ni = queue[q];
        processed++;
        for (size_t child = nodes[ni].first_out; child != SIZE_MAX;
             child = nodes[child].next_out) {
            if (degrees[child] > 0 && --degrees[child] == 0)
                queue[qn++] = child;
        }
    }
    return processed == node_count ? 0 : 1;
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
    uint32_t finding_unqualified_dimensions;
    int loss_unqualified;           /* loss evidence without exact accounting */
    int relationship_unqualified;   /* relationship evidence not qualified */
    int relationship_bad;           /* relationship validation found an error */
    int clock_unqualified;          /* temporal evidence not qualified (E2.2d) */
    int clock_bad;                  /* decisive temporal contradiction / malformed */
    int interrupted;                /* a bounded probe or resource limit cut evaluation short */
    /* E2.2e-M2 recorder-to-evidence reconciliation state. Plain ints; no
     * dynamic allocation. Initial state is unqualified/not performed. */
    int accounting_authority;       /* recorder accounting counters authoritative */
    int footage_scope_authority;    /* footage scope authority established */
    int reconciliation_done;        /* count reconciliation was performed */
    int reconciliation_match;       /* comparison consistent when performed */
    /* E2.2e-M3 conservation qualification state. conservation_applicable is
     * 1 when the accounting policy imposed conservation checking; 0 means
     * the mandatory conservation check was skipped and remains unqualified.
     * conservation_evaluated records that the conservation pass ran.
     * conservation_qualified requires evaluated balanced equations under
     * accounting authority. Plain ints; no dynamic allocation. */
    int conservation_applicable;    /* conservation checking imposed by policy */
    int conservation_evaluated;     /* the conservation pass ran */
    int conservation_qualified;     /* all applicable equations balanced */
    int completeness_candidate;     /* all non-dimension positive evidence holds */
    int final_decision_pending;     /* normal-path final decision not yet emitted */
} v_ctx;

/* Findings that qualify a specific dimension through loss_unqualified, global
 * completion state, or an out-of-band observation rather than a generic
 * implemented-dimension failure. */
static int v_is_relationship_finding(uint32_t k) {
    switch (k) {
        case C30E_V_FK_TASK_EXISTENCE_MISSING:
        case C30E_V_FK_TASK_CONTEXT_CONFLICT:
        case C30E_V_FK_PARENT_MISSING:
        case C30E_V_FK_PARENT_AMBIGUOUS:
        case C30E_V_FK_PARENT_CONFLICT:
        case C30E_V_FK_PARENT_SELF:
        case C30E_V_FK_PARENT_ABSENCE_UNRESOLVED:
        case C30E_V_FK_EXTERNAL_ROOT_NOT_DECLARED:
        case C30E_V_FK_CONTAINMENT_CYCLE:
        case C30E_V_FK_EDGE_ENDPOINT_MISSING:
        case C30E_V_FK_EDGE_ENDPOINT_AMBIGUOUS:
        case C30E_V_FK_EDGE_SELF_LINK:
        case C30E_V_FK_EDGE_CONFLICT:
        case C30E_V_FK_EDGE_REPEATED:
        case C30E_V_FK_EDGE_EVIDENCE_CONFLICT:
        case C30E_V_FK_EDGE_CYCLE:
        case C30E_V_FK_CROSS_SCOPE_FORBIDDEN:
        case C30E_V_FK_PARENT_COVERAGE_MISSING:
        case C30E_V_FK_DEPENDENCY_COVERAGE_MISSING:
        case C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING:
        case C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED:
        case C30E_V_FK_RELATIONSHIP_LIMIT:
        case C30E_V_FK_TASK_STATE_INVALID:
        case C30E_V_FK_TASK_LIFECYCLE_COVERAGE_MISSING:
        case C30E_V_FK_RELATIONSHIP_EXPECTATION_MALFORMED:
        case C30E_V_FK_ROOT_PARENT_CONFLICT:
        case C30E_V_FK_TASK_EXISTENCE_UNRESOLVED:
        case C30E_V_FK_TASK_COVERAGE_MISSING:
        case C30E_V_FK_TASK_COVERAGE_UNQUALIFIED:
        case C30E_V_FK_TASK_COVERAGE_CONFLICT:
            return 1;
        default:
            return 0;
    }
}

/* E2.2d: clock findings qualify ONLY the CLOCK dimension. They deliberately do
 * not set the generic dim_bad flag, which would unqualify previously qualified
 * identity, sequence, loss and relationship dimensions. */
static int v_is_clock_finding(uint32_t k) {
    switch (k) {
        case C30E_V_FK_CLOCK_UNSUPPORTED_DOMAIN:
        case C30E_V_FK_TIMESTAMP_UNAVAILABLE:
        case C30E_V_FK_TIMESTAMP_VALIDITY_INVALID:
        case C30E_V_FK_TIMESTAMP_VALIDITY_UNSPECIFIED:
        case C30E_V_FK_CLOCK_SCOPE_UNPROVEN:
        case C30E_V_FK_CLOCK_SCOPE_MISMATCH:
        case C30E_V_FK_TEMPORAL_TASK_UNRESOLVED:
        case C30E_V_FK_TEMPORAL_CONTEXT_AMBIGUOUS:
        case C30E_V_FK_INTERVAL_REVERSED:
        case C30E_V_FK_INTERVAL_UNCERTAIN:
        case C30E_V_FK_INTERVAL_INCOMPARABLE:
        case C30E_V_FK_TEMPORAL_ARITHMETIC_BOUNDARY:
        case C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT:
        case C30E_V_FK_LIFECYCLE_TEMPORAL_UNCERTAIN:
        case C30E_V_FK_TEMPORAL_COVERAGE_MISSING:
        case C30E_V_FK_GPU_TIMING_UNAVAILABLE:
        case C30E_V_FK_GPU_CLOCK_ERROR_UNQUALIFIED:
        case C30E_V_FK_GPU_CLOCK_ERROR_BOUND_EXCEEDED:
        case C30E_V_FK_GPU_LIFECYCLE_CONFLICT:
        case C30E_V_FK_GPU_TIMING_MALFORMED:
        case C30E_V_FK_GPU_STATE_INVALID:
        case C30E_V_FK_GPU_STATE_UNAVAILABLE:
        case C30E_V_FK_GPU_COMMAND_IDENTITY_UNAVAILABLE:
        case C30E_V_FK_GPU_COMMAND_IDENTITY_CONFLICT:
        case C30E_V_FK_TEMPORAL_LIMIT:
        case C30E_V_FK_TEMPORAL_PROBE_EXHAUSTED:
            return 1;
        /* INFO-only semantic notes never unqualify a dimension. */
        case C30E_V_FK_RESERVATION_TIME_NOT_OPERATION:
        case C30E_V_FK_TEMPORAL_DEPENDENCY_NO_CONSTRAINT:
        default:
            return 0;
    }
}

static int v_is_dim_finding(uint32_t k) {
    if (v_is_relationship_finding(k)) return 0;
    if (v_is_clock_finding(k)) return 0;
    /* Accounting findings are not identity, sequence, relationship or clock
     * findings. Conservation qualification is wired independently through the
     * E2.2e-M3 conservation pass results (balanced applicable equations
     * under accounting authority). */
    if (k >= C30E_V_FK_CONSERVATION_BALANCED &&
        k <= C30E_V_FK_FINAL_SNAPSHOT_STATE_CONFLICT) return 0;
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

static uint32_t v_finding_unqualified_dimensions(uint32_t k) {
    if (v_is_relationship_finding(k)) return C30E_V_DIM_RELATIONSHIP;
    if (v_is_clock_finding(k)) return C30E_V_DIM_CLOCK;

    switch (k) {
        case C30E_V_FK_ORDER_VIOLATION:
        case C30E_V_FK_ORDER_INDETERMINATE:
        case C30E_V_FK_SEQUENCE_GAP:
        case C30E_V_FK_AMBIGUOUS_WRAP:
        case C30E_V_FK_WRAP_UNESTABLISHED:
            return C30E_V_DIM_SEQUENCE;
        case C30E_V_FK_DUPLICATE_WRAP_AMBIGUOUS:
        case C30E_V_FK_WRAP_DECLARATION_CONFLICT:
        case C30E_V_FK_RUN_MISMATCH:
            return C30E_V_DIM_IDENTITY | C30E_V_DIM_SEQUENCE;
        case C30E_V_FK_DECLARED_LOSS:
        case C30E_V_FK_DROP_EPOCH_UNCERTAIN:
        case C30E_V_FK_DROP_EPOCH_EVIDENCE:
        case C30E_V_FK_LOSS_AGGREGATE_OVERFLOW:
            return C30E_V_DIM_LOSS;
        case C30E_V_FK_SNAPSHOT_MISSING:
        case C30E_V_FK_SNAPSHOT_RUN_MISMATCH:
        case C30E_V_FK_SNAPSHOT_PROVENANCE_MISSING:
        case C30E_V_FK_SNAPSHOT_KIND_UNSPECIFIED:
        case C30E_V_FK_SNAPSHOT_LIVE:
        case C30E_V_FK_SNAPSHOT_BINDING_MISSING:
        case C30E_V_FK_MALFORMED_PROVENANCE:
        case C30E_V_FK_UNSUPPORTED_SNAPSHOT_KIND:
        case C30E_V_FK_FINAL_SNAPSHOT_STATE_CONFLICT:
            return C30E_V_DIM_CONSERVATION;
        default:
            return v_is_dim_finding(k) ? C30E_V_DIM_IDENTITY : 0u;
    }
}

/* Explicitly unqualified dimensions, restricted to the defined set. */
static uint32_t v_unqualified_mask(const v_ctx *ctx) {
    uint32_t m = C30E_V_UNIMPLEMENTED_DIMENSIONS |
                 ctx->finding_unqualified_dimensions;
    /* An interrupted evaluation leaves every implemented dimension
     * unqualified. A merely dirty dimension invalidates the aggregate
     * (implemented_dimensions_valid) but does not poison sibling bits:
     * each dimension reports its own qualification state. */
    if (ctx->interrupted)
        m |= C30E_V_IMPLEMENTED_DIMENSIONS;
    if (ctx->loss_unqualified)
        m |= C30E_V_DIM_LOSS;
    if (ctx->relationship_unqualified)
        m |= C30E_V_DIM_RELATIONSHIP;
    if (ctx->clock_bad || ctx->clock_unqualified)
        m |= C30E_V_DIM_CLOCK;
    if (!ctx->conservation_qualified)
        m |= C30E_V_DIM_CONSERVATION;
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
    if (sev != C30E_V_SEV_INFO)
        ctx->finding_unqualified_dimensions |=
            v_finding_unqualified_dimensions((uint32_t)kind);
    if (v_is_relationship_finding((uint32_t)kind) && sev != C30E_V_SEV_INFO) {
        ctx->relationship_unqualified = 1;
        if (sev == C30E_V_SEV_ERROR) ctx->relationship_bad = 1;
    }
    if (v_is_clock_finding((uint32_t)kind) && sev != C30E_V_SEV_INFO) {
        ctx->clock_unqualified = 1;
        if (sev == C30E_V_SEV_ERROR) ctx->clock_bad = 1;
    }
    if (sev != C30E_V_SEV_INFO && v_is_dim_finding((uint32_t)kind))
        ctx->dim_bad = 1;
    switch (kind) {
        case C30E_V_FK_DROP_EPOCH_EVIDENCE:
        case C30E_V_FK_DROP_EPOCH_UNCERTAIN:
        case C30E_V_FK_LOSS_AGGREGATE_OVERFLOW:
            ctx->loss_unqualified = 1; /* loss activity, no exact category/count */
            break;
        case C30E_V_FK_PARENT_COVERAGE_MISSING:
        case C30E_V_FK_DEPENDENCY_COVERAGE_MISSING:
        case C30E_V_FK_PARENT_MISSING:
        case C30E_V_FK_PARENT_AMBIGUOUS:
        case C30E_V_FK_PARENT_ABSENCE_UNRESOLVED:
        case C30E_V_FK_EDGE_ENDPOINT_MISSING:
        case C30E_V_FK_EDGE_ENDPOINT_AMBIGUOUS:
        case C30E_V_FK_EDGE_EVIDENCE_CONFLICT:
        case C30E_V_FK_EDGE_CYCLE:
        case C30E_V_FK_TASK_CONTEXT_CONFLICT:
        case C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING:
        case C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED:
            ctx->relationship_unqualified = 1; /* relationship coverage incomplete */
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
        case C30E_V_FK_CLOCK_UNSUPPORTED_DOMAIN:
        case C30E_V_FK_TIMESTAMP_UNAVAILABLE:
        case C30E_V_FK_TIMESTAMP_VALIDITY_UNSPECIFIED:
        case C30E_V_FK_CLOCK_SCOPE_UNPROVEN:
        case C30E_V_FK_CLOCK_SCOPE_MISMATCH:
        case C30E_V_FK_INTERVAL_UNCERTAIN:
        case C30E_V_FK_INTERVAL_INCOMPARABLE:
        case C30E_V_FK_TEMPORAL_ARITHMETIC_BOUNDARY:
        case C30E_V_FK_LIFECYCLE_TEMPORAL_UNCERTAIN:
        case C30E_V_FK_TEMPORAL_COVERAGE_MISSING:
        case C30E_V_FK_GPU_CLOCK_ERROR_UNQUALIFIED:
        case C30E_V_FK_GPU_CLOCK_ERROR_BOUND_EXCEEDED:
        case C30E_V_FK_TEMPORAL_LIMIT:
        case C30E_V_FK_TEMPORAL_PROBE_EXHAUSTED:
        case C30E_V_FK_CONSERVATION_UNAVAILABLE:
        case C30E_V_FK_CONSERVATION_UNQUALIFIED:
            ctx->uncertain = 1;
            break;
        case C30E_V_FK_GPU_TIMING_UNAVAILABLE:
            if (sev != C30E_V_SEV_INFO)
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

/* E2.2e work in progress: independently evaluate the four arithmetic
 * equations, without allocating scratch. This is not a completeness gate.
 * These results are authoritative only after explicit run-bound assertions
 * of counter trust, scope, capture coherence and absence of recorder-side
 * wrap. The caller must not confuse checked addition here with proof that the
 * recorder's own counters or aggregation did not wrap. */
static void v_account_equation(v_ctx *ctx, unsigned equation, uint64_t lhs,
                               const uint64_t *terms, size_t n) {
    static const c30e_v_finding_kind contradiction[] = {
        C30E_V_FK_CONSERVATION_ATTEMPTED_CONTRADICTION,
        C30E_V_FK_CONSERVATION_ACCEPTED_CONTRADICTION,
        C30E_V_FK_CONSERVATION_COMMITTED_CONTRADICTION,
        C30E_V_FK_CONSERVATION_REGISTRATION_CONTRADICTION
    };
    c30e_v_account_equation *r = &ctx->rep->accounting[equation];
    uint64_t rhs = 0, difference = 0;
    r->observed_total = lhs;
    for (size_t i = 0; i < n; ++i) {
        if (v_add_u64(rhs, terms[i], &rhs) != 0) {
            r->result = C30E_V_ACCOUNT_RESULT_OVERFLOW;
            v_add(ctx, C30E_V_FK_CONSERVATION_OVERFLOW, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, equation + 1u);
            return;
        }
    }
    r->calculated_total = rhs;
    if (lhs == rhs) {
        r->result = C30E_V_ACCOUNT_RESULT_BALANCED;
        v_add(ctx, C30E_V_FK_CONSERVATION_BALANCED, C30E_V_SEV_INFO,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, equation + 1u);
        return;
    }
    r->observed_exceeds_calculated = (uint8_t)(lhs > rhs);
    if (lhs > rhs) (void)v_sub_u64(lhs, rhs, &difference);
    else (void)v_sub_u64(rhs, lhs, &difference);
    r->discrepancy = difference;
    r->result = C30E_V_ACCOUNT_RESULT_CONTRADICTION;
    v_add(ctx, contradiction[equation], C30E_V_SEV_ERROR,
          C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, difference);
}

static void v_account_pass(v_ctx *ctx, const c30e_cctv_stats *s,
                           const c30e_v_profile *p, const c30e_v_provenance *prov,
                           int authority) {
    ctx->conservation_evaluated = 1;
    if (!authority) {
        for (unsigned i = 0; i < C30E_V_ACCOUNT_EQUATIONS; ++i)
            ctx->rep->accounting[i].result = C30E_V_ACCOUNT_RESULT_UNQUALIFIED;
        v_add(ctx, s ? C30E_V_FK_CONSERVATION_UNQUALIFIED
                     : C30E_V_FK_CONSERVATION_UNAVAILABLE,
              C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION,
              SIZE_MAX, 0, 0, 0, 0);
        return;
    }
    {
        const uint64_t e1[] = {s->accepted, s->dropped_capacity,
            s->dropped_retired, s->dropped_shutdown, s->dropped_conflict,
            s->dropped_invalid};
        const uint64_t e2[] = {s->committed, s->abandoned, s->outstanding};
        const uint64_t e3[] = {s->collected, s->lost, s->pending};
        const uint64_t e4[] = {s->registrations, s->dropped_admission};
        v_account_equation(ctx, 0, s->attempted, e1, 6);
        v_account_equation(ctx, 1, s->accepted, e2, 3);
        v_account_equation(ctx, 2, s->committed, e3, 3);
        v_account_equation(ctx, 3, s->registrations_attempted, e4, 2);
    }
    /* E5: full-width drop-epoch consistency, imposed only under the declared
     * drop-epoch policy, scope qualification and capture authority. The epoch
     * advances once per event lost to dropped_capacity, dropped_retired,
     * dropped_shutdown, dropped_conflict or explicit discard (lost); never
     * for invalid ids, registration/admission or allocation failures. */
    if (p->drop_epoch_policy == C30E_V_DROP_EPOCH_CONSISTENCY) {
        c30e_v_account_equation *r = &ctx->rep->accounting[4];
        const uint64_t e5[] = {s->dropped_capacity, s->dropped_retired,
                               s->dropped_shutdown, s->dropped_conflict,
                               s->lost};
        uint64_t rhs = 0, difference = 0;
        int overflow = 0;
        r->observed_total = s->drop_epoch;
        if (prov->drop_epoch_scope_qualified != 1) {
            r->result = C30E_V_ACCOUNT_RESULT_UNQUALIFIED;
            v_add(ctx, C30E_V_FK_DROP_EPOCH_SCOPE_UNPROVEN, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
        } else {
            for (size_t i = 0; i < 5; ++i)
                if (v_add_u64(rhs, e5[i], &rhs) != 0) { overflow = 1; break; }
            if (overflow) {
                r->result = C30E_V_ACCOUNT_RESULT_OVERFLOW;
                v_add(ctx, C30E_V_FK_DROP_EPOCH_OVERFLOW, C30E_V_SEV_ERROR,
                      C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
            } else if (s->drop_epoch == rhs) {
                r->result = C30E_V_ACCOUNT_RESULT_BALANCED;
                r->calculated_total = rhs;
                v_add(ctx, C30E_V_FK_DROP_EPOCH_BALANCED, C30E_V_SEV_INFO,
                      C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
            } else {
                r->result = C30E_V_ACCOUNT_RESULT_CONTRADICTION;
                r->calculated_total = rhs;
                r->observed_exceeds_calculated = (uint8_t)(s->drop_epoch > rhs);
                if (s->drop_epoch > rhs) (void)v_sub_u64(s->drop_epoch, rhs, &difference);
                else (void)v_sub_u64(rhs, s->drop_epoch, &difference);
                r->discrepancy = difference;
                v_add(ctx, C30E_V_FK_DROP_EPOCH_CONTRADICTION, C30E_V_SEV_ERROR,
                      C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, difference);
            }
        }
    }
}

/* E2.2e-M2 recorder-to-evidence reconciliation.
 *
 * Compares recorder-reported stats.collected with authoritative admitted
 * unique event identities. Performed only when accounting authority holds
 * (stats.collected is trustworthy) and footage-scope authority holds (the
 * supplied footage's collection boundary is provenance-qualified). Footage
 * scope is never inferred from record counts or snapshot kind.
 *
 * Reconciliation facts (plain ints; no dynamic allocation):
 *   stats.collected        recorder-reported cumulative collected events
 *   raw_count              raw supplied record count (diagnostic fact)
 *   admitted_unique        structurally admitted unique event identities
 *   rejected_count         records failing admission (diagnostic fact)
 *
 * Balanced requires matching counts under COMPLETE_CUMULATIVE, or admitted
 * identities fewer than collected under DECLARED_SUBSET (partial coverage
 * legitimately misses the full collected count -- it is not, by itself, a
 * contradiction). Excess admitted identities always contradict.
 * Missing/unexpected/conflicting expected evidence is reported separately
 * by the independent expectation pass and is not compensated by duplicates.
 */
static void v_reconciliation_pass(v_ctx *ctx, const c30e_cctv_stats *s,
                                  const c30e_v_profile *p,
                                  const c30e_v_provenance *prov,
                                  int stats_present, int provenance_usable,
                                  int accounting_authority,
                                  uint64_t admitted_unique,
                                  uint64_t raw_count, uint64_t rejected_count) {
    int footage_authority = 0;
    int reconciliation_done = 0;
    int reconciliation_match = 0;

    ctx->accounting_authority = accounting_authority;
    ctx->footage_scope_authority = 0;
    ctx->reconciliation_done = 0;
    ctx->reconciliation_match = 0;
    (void)raw_count; (void)rejected_count; /* retained diagnostic facts */

    if (s == NULL || p == NULL || prov == NULL) return;

    if (!stats_present || !accounting_authority) {
        v_add(ctx, C30E_V_FK_RECONCILIATION_IDENTITY_UNPROVEN,
              C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION,
              SIZE_MAX, 0, 0, 0, 0);
        return;
    }

    /* Footage-scope authority: a declared scope plus provenance qualification.
     * UNKNOWN means no scope has been established -- not a claim. Footage
     * authority is never inferred from matching record counts or snapshot
     * kind. */
    if (p->footage_scope == C30E_V_FOOTAGE_SCOPE_UNKNOWN) {
        if (provenance_usable)
            v_add(ctx, C30E_V_FK_FOOTAGE_SCOPE_UNKNOWN, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
        return;
    }
    if (p->footage_scope == C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE ||
        p->footage_scope == C30E_V_FOOTAGE_SCOPE_DECLARED_SUBSET) {
        if (provenance_usable == 1 && prov->footage_scope_qualified == 1) {
            footage_authority = 1;
        } else {
            v_add(ctx, C30E_V_FK_RECONCILIATION_SCOPE_UNPROVEN,
                  C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION,
                  SIZE_MAX, 0, 0, 0, 0);
            return;
        }
    } else {
        /* Unknown/unrecognized scope value: fail closed. */
        if (provenance_usable)
            v_add(ctx, C30E_V_FK_FOOTAGE_SCOPE_UNKNOWN, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
        return;
    }

    if (!footage_authority) return;

    /* Count reconciliation with checked arithmetic. Duplicates do not
     * compensate for missing identities; rejected records do not satisfy
     * collected-event coverage. */
    reconciliation_done = 1;
    if (admitted_unique == s->collected) {
        reconciliation_match = 1;
        v_add(ctx, C30E_V_FK_RECONCILIATION_BALANCED, C30E_V_SEV_INFO,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, s->collected);
    } else if (p->footage_scope == C30E_V_FOOTAGE_SCOPE_DECLARED_SUBSET &&
               admitted_unique < s->collected) {
        /* Declared partial coverage: fewer admitted identities than the full
         * collected count is expected, not a contradiction. */
        reconciliation_match = 1;
        v_add(ctx, C30E_V_FK_RECONCILIATION_BALANCED, C30E_V_SEV_INFO,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, s->collected);
    } else {
        reconciliation_match = 0;
        uint64_t diff = 0;
        int overflow = 0;
        if (admitted_unique > s->collected) {
            if (v_sub_u64(admitted_unique, s->collected, &diff) != 0)
                overflow = 1;
        } else {
            if (v_sub_u64(s->collected, admitted_unique, &diff) != 0)
                overflow = 1;
        }
        if (overflow) {
            v_add(ctx, C30E_V_FK_RECONCILIATION_CONTRADICTION, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, UINT64_MAX);
        } else {
            v_add(ctx, C30E_V_FK_RECONCILIATION_CONTRADICTION, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, diff);
        }
    }

    ctx->footage_scope_authority = footage_authority;
    ctx->reconciliation_done = reconciliation_done;
    ctx->reconciliation_match = reconciliation_match;
}

static void v_refresh_dimension_state(v_ctx *ctx) {
    c30e_v_report *r = ctx->rep;
    r->unqualified_dimensions = v_unqualified_mask(ctx) |
        (C30E_V_IMPLEMENTED_DIMENSIONS & ~r->dimensions_evaluated);
    if (r->findings_truncated)
        r->unqualified_dimensions |= C30E_V_IMPLEMENTED_DIMENSIONS;

    r->implemented_dimensions_valid =
        (uint8_t)(ctx->dim_bad == 0 && ctx->loss_unqualified == 0 &&
                  !ctx->relationship_bad && !ctx->relationship_unqualified &&
                  !ctx->clock_bad && !ctx->clock_unqualified &&
                  !ctx->interrupted &&
                  r->dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS &&
                  !(r->unqualified_dimensions & C30E_V_IMPLEMENTED_DIMENSIONS) &&
                  !r->findings_truncated);
}

static void v_finalize(v_ctx *ctx) {
    c30e_v_report *r = ctx->rep;
    v_refresh_dimension_state(ctx);

    r->completeness_established = 0;
    if (ctx->final_decision_pending) {
        int positive =
            ctx->completeness_candidate &&
            r->api_status == C30E_V_OK &&
            !ctx->decisive && !ctx->incomplete && !ctx->uncertain &&
            !ctx->loss_unqualified && !ctx->interrupted &&
            !r->findings_truncated &&
            r->dimensions_evaluated == C30E_V_IMPLEMENTED_DIMENSIONS &&
            !(r->unqualified_dimensions & C30E_V_IMPLEMENTED_DIMENSIONS) &&
            r->implemented_dimensions_valid;
        if (positive) {
            v_add(ctx, C30E_V_FK_EVIDENCE_COMPLETE, C30E_V_SEV_INFO,
                  C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0, 0);
            if (!r->findings_truncated)
                r->completeness_established = 1;
        } else {
            v_add(ctx, C30E_V_FK_TRACE_COMPLETION_UNQUALIFIED,
                  C30E_V_SEV_INFO, C30E_V_BASIS_INFERENCE, SIZE_MAX,
                  0, 0, 0, r->unqualified_dimensions);
        }

        /* The terminal diagnostic can itself exhaust capacity. Reconcile all
         * public result fields after it has been emitted. */
        v_refresh_dimension_state(ctx);
        if (r->findings_truncated)
            r->completeness_established = 0;
    }

    if (ctx->decisive) {
        r->classification = C30E_V_INVALID;
    } else if (ctx->incomplete) {
        r->classification = C30E_V_DESCRIPTIVE_INCOMPLETE;
    } else if (ctx->uncertain || r->findings_truncated) {
        r->classification = C30E_V_INDETERMINATE;
    } else if (r->completeness_established && r->api_status == C30E_V_OK &&
               r->implemented_dimensions_valid) {
        r->classification = C30E_V_COMPLETE_FOR_PROFILE;
    } else {
        r->classification = C30E_V_INDETERMINATE;
    }
}

/* ---- E2.2d temporal correlation ---------------------------------------------
 * Every check below consumes only records admitted by the accepted graph
 * boundary. Nothing here re-admits a rejected record, promotes inferred or
 * unavailable evidence, converts reservation time to operation time, compares
 * incomparable clock lanes, or infers ordering from array/producer order. */

static void v_tpair(v_ctx *ctx, uint64_t first, uint64_t second,
                    uint64_t clock_error_ns, int comparable, int error_qualified,
                    int definitive_grade,
                    size_t index, uint32_t pid, uint32_t seq, uint64_t task,
                    uint64_t hint) {
    uint64_t difference = 0;
    if (!comparable) {
        v_add(ctx, C30E_V_FK_INTERVAL_INCOMPARABLE, C30E_V_SEV_INFO,
              C30E_V_BASIS_INFERENCE, index, pid, seq, task, hint);
        return;
    }
    if (v_sub_u64(first <= second ? second : first,
                   first <= second ? first : second, &difference) != 0) {
        v_add(ctx, C30E_V_FK_TEMPORAL_ARITHMETIC_BOUNDARY,
              C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE,
              index, pid, seq, task, 0);
        return;
    }
    if (!error_qualified) {
        v_add(ctx, C30E_V_FK_INTERVAL_UNCERTAIN, C30E_V_SEV_WARNING,
              C30E_V_BASIS_INFERENCE, index, pid, seq, task, difference);
        return;
    }
    if (difference <= clock_error_ns &&
        (difference != 0 || clock_error_ns != 0)) {
        v_add(ctx, C30E_V_FK_INTERVAL_UNCERTAIN, C30E_V_SEV_WARNING,
              C30E_V_BASIS_INFERENCE, index, pid, seq, task, difference);
        return;
    }
    if (!definitive_grade) {
        v_add(ctx, C30E_V_FK_INTERVAL_UNCERTAIN, C30E_V_SEV_WARNING,
              C30E_V_BASIS_INFERENCE, index, pid, seq, task, difference);
        return;
    }
    if (difference == 0) return; /* equal, direct and zero-error is valid */
    if (first < second) return;
    v_add(ctx, C30E_V_FK_INTERVAL_REVERSED, C30E_V_SEV_ERROR,
          C30E_V_BASIS_OBSERVED, index, pid, seq, task, difference);
}

static uint16_t v_gpu_host_applicable(uint8_t state) {
    uint16_t encode = C30E_V_TIME_GPU_HOST_ENCODE;
    uint16_t commit = C30E_V_TIME_GPU_HOST_COMMIT;
    uint16_t scheduled = C30E_V_TIME_GPU_HOST_SCHEDULED;
    uint16_t completed = C30E_V_TIME_GPU_HOST_COMPLETED;
    uint16_t consumed = C30E_V_TIME_GPU_HOST_CONSUMED;
    switch (state) {
        case C30E_GPU_ENCODE:
            return encode;
        case C30E_GPU_COMMIT:
            return encode | commit;
        case C30E_GPU_SCHEDULED:
            return encode | commit | scheduled;
        case C30E_GPU_COMPLETED:
        case C30E_GPU_PUBLISHED:
            return encode | commit | scheduled | completed;
        case C30E_GPU_CONSUMED:
            return encode | commit | scheduled | completed | consumed;
        case C30E_GPU_DISCARDED:
            return encode | commit | scheduled | completed;
        default:
            return 0;
    }
}

static void v_timing_coverage(v_ctx *ctx, const c30e_v_profile *p,
                              int gpu, size_t index,
                              const c30e_cctv_event_header *h,
                              uint64_t detail) {
    c30e_v_severity severity =
        gpu && p->gpu_timing_policy == C30E_V_GPU_TIMING_OPTIONAL
            ? C30E_V_SEV_INFO : C30E_V_SEV_WARNING;
    v_add(ctx, gpu ? C30E_V_FK_GPU_TIMING_UNAVAILABLE
                   : C30E_V_FK_TEMPORAL_COVERAGE_MISSING,
          severity, C30E_V_BASIS_INFERENCE, index, h->producer_id,
          h->producer_sequence, h->task_id, detail);
}

/* Returns 0 when evaluation completed, -1 when a bounded probe was exhausted
 * (the caller fails closed through budget_fail). */
static int v_temporal_pass(v_ctx *ctx, const c30e_v_input *in,
                           const c30e_v_profile *p,
                           const c30e_v_provenance *pv, int provenance_usable,
                           const uint8_t *record_valid,
                           v_task_time *task_times,
                           size_t node_count, v_task_node *task_nodes,
                           v_task_slot *task_table, size_t task_n,
                           size_t task_mask,
                           v_gpu_slot *gpu_table, size_t gpu_n, size_t gpu_mask) {
    int scope_mode = (int)p->clock_scope;
    int scope_established = (scope_mode != C30E_V_CLOCK_SCOPE_NONE) &&
                            provenance_usable && pv->clock_scope_comparable == 1;
    int unspec_emitted = 0;
    int origin_unproven_emitted = 0, err_unqualified_emitted = 0;
    int err_bound_emitted = 0, scope_mismatch_emitted = 0;
    int context_ambiguous_emitted = 0, reservation_emitted = 0;
    int dependency_note_emitted = 0;

    if (scope_mode < (int)C30E_V_CLOCK_SCOPE_NONE ||
        scope_mode > (int)C30E_V_CLOCK_SCOPE_RUN) {
        v_add(ctx, C30E_V_FK_CLOCK_SCOPE_UNPROVEN, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, (uint64_t)scope_mode);
        scope_established = 0;
    } else if (scope_mode != C30E_V_CLOCK_SCOPE_NONE && !scope_established) {
        v_add(ctx, C30E_V_FK_CLOCK_SCOPE_UNPROVEN, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, (uint64_t)scope_mode);
    }

    for (size_t i = 0; i < in->event_count; i++) {
        c30e_cctv_event ev;
        const c30e_cctv_event_header *h;
        uint8_t dom_bit = 0;
        uint16_t field_mask = in->timing_availability
            ? in->timing_availability[i] : 0;
        size_t node = SIZE_MAX;
        int task_bearing, rc;

        if (!record_valid[i]) continue;
        if (v_copy_event(&in->events[i], &ev) != 0) continue;
        h = &ev.hdr;
        if ((field_mask & (uint16_t)~C30E_V_TIME_ALL) != 0 ||
            (h->event_family != C30E_EV_CPU &&
             (field_mask & (C30E_V_TIME_CPU_SCHEDULED_IN |
                            C30E_V_TIME_CPU_SCHEDULED_OUT)) != 0) ||
            (h->event_family != C30E_EV_GPU &&
             (field_mask & (C30E_V_TIME_GPU_HOST_ENCODE |
                            C30E_V_TIME_GPU_HOST_COMMIT |
                            C30E_V_TIME_GPU_HOST_SCHEDULED |
                            C30E_V_TIME_GPU_HOST_COMPLETED |
                            C30E_V_TIME_GPU_HOST_CONSUMED |
                            C30E_V_TIME_GPU_START |
                            C30E_V_TIME_GPU_END)) != 0)) {
            v_add(ctx, C30E_V_FK_GPU_TIMING_MALFORMED, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_ASSERTION, i, h->producer_id,
                  h->producer_sequence, h->task_id, field_mask);
            field_mask = 0;
        }

        if (h->clock_domain == C30E_CLOCK_HOST_MONOTONIC)
            dom_bit = C30E_V_CLOCK_DOMAIN_HOST_MONOTONIC;
        else if (h->clock_domain == C30E_CLOCK_UNAVAILABLE)
            dom_bit = C30E_V_CLOCK_DOMAIN_UNAVAILABLE;
        if (dom_bit == 0 || (p->supported_clock_domains & dom_bit) == 0) {
            v_add(ctx, C30E_V_FK_CLOCK_UNSUPPORTED_DOMAIN, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_OBSERVED, i, h->producer_id,
                  h->producer_sequence, h->task_id, h->clock_domain);
        } else if (h->clock_domain == C30E_CLOCK_UNAVAILABLE) {
            v_add(ctx, C30E_V_FK_TIMESTAMP_UNAVAILABLE, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_OBSERVED, i, h->producer_id,
                  h->producer_sequence, h->task_id, h->timestamp_ns);
        } else if (p->validity_policy == C30E_V_VALIDITY_BASELINE) {
            /* Whole-byte acceptance only; no meaning is assigned to bits. */
            if (h->validity_flags != 1) {
                v_add(ctx, C30E_V_FK_TIMESTAMP_VALIDITY_INVALID,
                      C30E_V_SEV_ERROR, C30E_V_BASIS_OBSERVED, i,
                      h->producer_id, h->producer_sequence, h->task_id,
                      h->validity_flags);
            }
        } else {
            if (!unspec_emitted) {
                unspec_emitted = 1;
                v_add(ctx, C30E_V_FK_TIMESTAMP_VALIDITY_UNSPECIFIED,
                      C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION, SIZE_MAX,
                      0, 0, 0, h->validity_flags);
            }
        }

        if (h->timestamp_ns != 0 && !reservation_emitted) {
            reservation_emitted = 1;
            v_add(ctx, C30E_V_FK_RESERVATION_TIME_NOT_OPERATION,
                  C30E_V_SEV_INFO, C30E_V_BASIS_INFERENCE, SIZE_MAX,
                  0, 0, 0, h->timestamp_ns);
        }

        task_bearing = (h->event_family == C30E_EV_TASK ||
                        h->event_family == C30E_EV_CPU ||
                        h->event_family == C30E_EV_SYNC ||
                        h->event_family == C30E_EV_GPU);
        if (task_bearing) {
            rc = v_task_find(task_table, task_n, task_mask, h->task_id, &node);
            if (rc < 0) {
                v_add(ctx, C30E_V_FK_TEMPORAL_PROBE_EXHAUSTED,
                      C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, i,
                      h->producer_id, h->producer_sequence, h->task_id,
                      C30E_V_MAX_PROBE);
                return -1;
            }
            if (rc == 0 && node < node_count &&
                (task_nodes[node].existence_evidence_mask &
                 (1u << C30E_V_EDGE_EVIDENCE_OBSERVED)) != 0 &&
                !task_nodes[node].context_conflict &&
                !task_nodes[node].context_uncertain) {
                if (h->event_family == C30E_EV_TASK && h->task_id != 0 &&
                    ev.task.task_state >= C30E_TASK_CREATED &&
                    ev.task.task_state <= C30E_TASK_GPU_DISCARDED &&
                    (h->observation_grade == C30E_GRADE_DIRECT ||
                     h->observation_grade == C30E_GRADE_INFERRED)) {
                    v_task_time *tt = &task_times[node];
                    uint32_t bit = 1u << (ev.task.task_state - C30E_TASK_CREATED);
                    if (!tt->producer_seen) {
                        tt->producer_id = h->producer_id;
                        tt->producer_seen = 1;
                    }
                    if (h->observation_grade == C30E_GRADE_DIRECT)
                        tt->direct_states |= bit;
                    else if (h->observation_grade == C30E_GRADE_INFERRED)
                        tt->inferred_states |= bit;
                }
                if (scope_mode == C30E_V_CLOCK_SCOPE_PRODUCER &&
                    scope_established && h->event_family == C30E_EV_TASK &&
                    (h->observation_grade == C30E_GRADE_DIRECT ||
                     h->observation_grade == C30E_GRADE_INFERRED) &&
                    task_times[node].producer_seen &&
                    task_times[node].producer_id != h->producer_id &&
                    !scope_mismatch_emitted) {
                    scope_mismatch_emitted = 1;
                    v_add(ctx, C30E_V_FK_CLOCK_SCOPE_MISMATCH,
                          C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, i,
                          h->producer_id, h->producer_sequence, h->task_id,
                          task_times[node].producer_id);
                }
            } else if (rc == 0 && node < node_count &&
                       (task_nodes[node].context_conflict ||
                        task_nodes[node].context_uncertain)) {
                if (!context_ambiguous_emitted) {
                    context_ambiguous_emitted = 1;
                    v_add(ctx, C30E_V_FK_TEMPORAL_CONTEXT_AMBIGUOUS,
                          C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, i,
                          h->producer_id, h->producer_sequence, h->task_id, 0);
                }
            } else {
                v_add(ctx, C30E_V_FK_TEMPORAL_TASK_UNRESOLVED,
                      C30E_V_SEV_INFO, C30E_V_BASIS_INFERENCE, i,
                      h->producer_id, h->producer_sequence, h->task_id, 0);
                if (p->require_temporal_lifecycle)
                    v_add(ctx, C30E_V_FK_TEMPORAL_COVERAGE_MISSING,
                          C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, i,
                          h->producer_id, h->producer_sequence, h->task_id, 0);
            }
        }

        if (h->event_family == C30E_EV_EDGE && !dependency_note_emitted) {
            dependency_note_emitted = 1;
            v_add(ctx, C30E_V_FK_TEMPORAL_DEPENDENCY_NO_CONSTRAINT,
                  C30E_V_SEV_INFO, C30E_V_BASIS_INFERENCE, i,
                  h->producer_id, h->producer_sequence, h->task_id,
                  ev.edge.edge_type);
        }

        if (h->event_family == C30E_EV_CPU &&
            (p->gpu_rule_mask & C30E_V_GPU_RULE_CPU_SCHEDULE_INTERVAL)) {
            uint16_t required = C30E_V_TIME_CPU_SCHEDULED_IN |
                                C30E_V_TIME_CPU_SCHEDULED_OUT;
            int origin_ok = provenance_usable &&
                            pv->cpu_timing_origin_qualified == 1;
            if ((field_mask & required) != required) {
                v_timing_coverage(ctx, p, 0, i, h,
                                  (uint64_t)(required & ~field_mask));
            } else if (h->observation_grade == C30E_GRADE_UNAVAILABLE) {
                v_timing_coverage(ctx, p, 0, i, h, field_mask);
            } else {
                if (!origin_ok && !origin_unproven_emitted) {
                    origin_unproven_emitted = 1;
                    v_add(ctx, C30E_V_FK_CLOCK_SCOPE_UNPROVEN,
                          C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION, i,
                          h->producer_id, h->producer_sequence, h->task_id,
                          C30E_V_CLOCK_SCOPE_RUN);
                }
                v_tpair(ctx, ev.cpu.scheduled_in_ns,
                        ev.cpu.scheduled_out_ns, 0, origin_ok, 1,
                        h->observation_grade == C30E_GRADE_DIRECT,
                        i, h->producer_id, h->producer_sequence, h->task_id, 2);
            }
        }

        if (h->event_family == C30E_EV_GPU) {
            const uint32_t gpu_state_rules =
                C30E_V_GPU_RULE_COMPLETED_PUBLISHED |
                C30E_V_GPU_RULE_PUBLISHED_CONSUMED |
                C30E_V_GPU_RULE_TERMINAL_EXCL;
            const uint32_t gpu_timing_rules =
                C30E_V_GPU_RULE_HOST_STAGE_ORDER |
                C30E_V_GPU_RULE_EXEC_INTERVAL;
            const uint32_t gpu_temporal_rules =
                gpu_state_rules | gpu_timing_rules;
            int gpu_state_valid =
                ev.gpu.gpu_state >= C30E_GPU_ENCODE &&
                ev.gpu.gpu_state <= C30E_GPU_REFUSED;
            int gpu_grade_valid =
                h->observation_grade == C30E_GRADE_DIRECT ||
                h->observation_grade == C30E_GRADE_INFERRED ||
                h->observation_grade == C30E_GRADE_UNAVAILABLE;

            if ((p->gpu_rule_mask & gpu_temporal_rules) != 0) {
                if (!gpu_state_valid)
                    v_add(ctx, C30E_V_FK_GPU_STATE_INVALID, C30E_V_SEV_ERROR,
                          C30E_V_BASIS_OBSERVED, i, h->producer_id,
                          h->producer_sequence, h->task_id, ev.gpu.gpu_state);
                if (!gpu_grade_valid)
                    v_add(ctx, C30E_V_FK_GPU_STATE_INVALID, C30E_V_SEV_ERROR,
                          C30E_V_BASIS_OBSERVED, i, h->producer_id,
                          h->producer_sequence, h->task_id,
                          h->observation_grade);
            }

            if ((p->gpu_rule_mask & gpu_state_rules) != 0 &&
                gpu_state_valid && gpu_grade_valid) {
                size_t gslot = 0;
                if (h->observation_grade == C30E_GRADE_UNAVAILABLE) {
                    v_add(ctx, C30E_V_FK_GPU_STATE_UNAVAILABLE,
                          C30E_V_SEV_WARNING, C30E_V_BASIS_OBSERVED, i,
                          h->producer_id, h->producer_sequence, h->task_id,
                          ev.gpu.gpu_state);
                    v_add(ctx, C30E_V_FK_TEMPORAL_COVERAGE_MISSING,
                          C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, i,
                          h->producer_id, h->producer_sequence, h->task_id,
                          ev.gpu.gpu_state);
                } else {
                    rc = v_gpu_insert(gpu_table, gpu_n, gpu_mask,
                                      &ev.gpu, h, &gslot);
                    if (rc == -1) {
                        v_add(ctx, C30E_V_FK_TEMPORAL_PROBE_EXHAUSTED,
                              C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, i,
                              h->producer_id, h->producer_sequence, h->task_id,
                              C30E_V_MAX_PROBE);
                        return -1;
                    }
                    if (rc == -2)
                        v_add(ctx, C30E_V_FK_GPU_COMMAND_IDENTITY_UNAVAILABLE,
                              C30E_V_SEV_WARNING, C30E_V_BASIS_OBSERVED, i,
                              h->producer_id, h->producer_sequence,
                              h->task_id, ev.gpu.device_id == 0
                                  ? ev.gpu.device_id : ev.gpu.command_id);
                    else if (rc == -3)
                        v_add(ctx, C30E_V_FK_GPU_COMMAND_IDENTITY_CONFLICT,
                              C30E_V_SEV_WARNING, C30E_V_BASIS_OBSERVED, i,
                              h->producer_id, h->producer_sequence,
                              h->task_id, ev.gpu.command_id);
                    if (rc == -2 || rc == -3)
                        v_add(ctx, C30E_V_FK_TEMPORAL_COVERAGE_MISSING,
                              C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, i,
                              h->producer_id, h->producer_sequence, h->task_id,
                              ev.gpu.command_id);
                }
            }

            if ((p->gpu_rule_mask & gpu_timing_rules) != 0 &&
                (!gpu_state_valid || !gpu_grade_valid))
                v_timing_coverage(ctx, p, 1, i, h,
                                  gpu_state_valid ? h->observation_grade
                                                  : ev.gpu.gpu_state);
            if ((p->gpu_rule_mask & gpu_timing_rules) != 0 &&
                gpu_state_valid && gpu_grade_valid) {
                uint64_t err = ev.gpu.clock_error_ns;
                int host_origin_ok = provenance_usable &&
                                     pv->gpu_timing_origin_qualified == 1;
                int exec_origin_ok = provenance_usable &&
                                     pv->gpu_execution_origin_qualified == 1;
                int err_ok = p->clock_error_policy ==
                             C30E_V_CLOCK_ERROR_OPTIONAL ? err == 0 : 0;
                int direct = h->observation_grade == C30E_GRADE_DIRECT;
                int timing_unavail_emitted = 0;

                if (p->clock_error_policy == C30E_V_CLOCK_ERROR_REQUIRED) {
                    if (!provenance_usable || pv->clock_error_qualified != 1) {
                        if (!err_unqualified_emitted) {
                            err_unqualified_emitted = 1;
                            v_add(ctx, C30E_V_FK_GPU_CLOCK_ERROR_UNQUALIFIED,
                                  C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION, i,
                                  h->producer_id, h->producer_sequence,
                                  h->task_id, err);
                        }
                    } else if (err > p->max_clock_error_ns) {
                        if (!err_bound_emitted) {
                            err_bound_emitted = 1;
                            v_add(ctx, C30E_V_FK_GPU_CLOCK_ERROR_BOUND_EXCEEDED,
                                  C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION, i,
                                  h->producer_id, h->producer_sequence,
                                  h->task_id, err);
                        }
                    } else {
                        err_ok = 1;
                    }
                }
                if (p->gpu_rule_mask & C30E_V_GPU_RULE_HOST_STAGE_ORDER) {
                    static const uint16_t stage_bits[] = {
                        C30E_V_TIME_GPU_HOST_ENCODE,
                        C30E_V_TIME_GPU_HOST_COMMIT,
                        C30E_V_TIME_GPU_HOST_SCHEDULED,
                        C30E_V_TIME_GPU_HOST_COMPLETED,
                        C30E_V_TIME_GPU_HOST_CONSUMED
                    };
                    const uint64_t stage_values[] = {
                        ev.gpu.host_encode_ns, ev.gpu.host_commit_ns,
                        ev.gpu.host_scheduled_ns, ev.gpu.host_completed_ns,
                        ev.gpu.host_consumed_ns
                    };
                    uint16_t applicable =
                        v_gpu_host_applicable(ev.gpu.gpu_state);
                    int missing = 0;
                    int authority_missing =
                        applicable != 0 &&
                        h->observation_grade == C30E_GRADE_INFERRED;
                    if (!host_origin_ok && !origin_unproven_emitted) {
                        origin_unproven_emitted = 1;
                        v_add(ctx, C30E_V_FK_CLOCK_SCOPE_UNPROVEN,
                              C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION, i,
                              h->producer_id, h->producer_sequence, h->task_id,
                              C30E_V_CLOCK_SCOPE_RUN);
                    }
                    for (size_t j = 0; j < sizeof(stage_bits) /
                                                   sizeof(stage_bits[0]); j++) {
                        if ((applicable & stage_bits[j]) != 0 &&
                            ((field_mask & stage_bits[j]) == 0 ||
                             h->observation_grade == C30E_GRADE_UNAVAILABLE))
                            missing = 1;
                    }
                    for (size_t j = 0; j + 1 < sizeof(stage_bits) /
                                                   sizeof(stage_bits[0]); j++) {
                        uint16_t pair = stage_bits[j] | stage_bits[j + 1];
                        if ((applicable & pair) != pair) continue;
                        if ((field_mask & pair) != pair ||
                            h->observation_grade == C30E_GRADE_UNAVAILABLE)
                            continue;
                        v_tpair(ctx, stage_values[j], stage_values[j + 1],
                                err, host_origin_ok, err_ok, direct, i,
                                h->producer_id, h->producer_sequence,
                                h->task_id, 3);
                    }
                    if (authority_missing)
                        v_add(ctx, C30E_V_FK_TEMPORAL_COVERAGE_MISSING,
                              C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, i,
                              h->producer_id, h->producer_sequence, h->task_id,
                              applicable);
                    if (missing && !timing_unavail_emitted) {
                        timing_unavail_emitted = 1;
                        v_timing_coverage(ctx, p, 1, i, h, applicable);
                    }
                }
                if (p->gpu_rule_mask & C30E_V_GPU_RULE_EXEC_INTERVAL) {
                    int exec_applicable =
                        ev.gpu.gpu_state == C30E_GPU_COMPLETED ||
                        ev.gpu.gpu_state == C30E_GPU_PUBLISHED ||
                        ev.gpu.gpu_state == C30E_GPU_CONSUMED ||
                        ev.gpu.gpu_state == C30E_GPU_DISCARDED;
                    uint16_t required = C30E_V_TIME_GPU_START |
                                        C30E_V_TIME_GPU_END;
                    if (exec_applicable && ev.gpu.gpu_time_valid > 1) {
                        v_add(ctx, C30E_V_FK_GPU_TIMING_MALFORMED,
                              C30E_V_SEV_ERROR, C30E_V_BASIS_OBSERVED, i,
                              h->producer_id, h->producer_sequence,
                              h->task_id, ev.gpu.gpu_time_valid);
                    } else if (exec_applicable &&
                               ev.gpu.gpu_time_valid == 0 &&
                               (field_mask & required) != 0) {
                        v_add(ctx, C30E_V_FK_GPU_TIMING_MALFORMED,
                              C30E_V_SEV_ERROR, C30E_V_BASIS_ASSERTION, i,
                              h->producer_id, h->producer_sequence,
                              h->task_id, field_mask & required);
                    } else if (exec_applicable &&
                               (ev.gpu.gpu_time_valid != 1 ||
                                (field_mask & required) != required ||
                                h->observation_grade == C30E_GRADE_UNAVAILABLE)) {
                        if (!timing_unavail_emitted) {
                            timing_unavail_emitted = 1;
                            v_timing_coverage(ctx, p, 1, i, h,
                                              (uint64_t)(required & ~field_mask));
                        }
                    } else if (exec_applicable) {
                        if (!exec_origin_ok && !origin_unproven_emitted) {
                            origin_unproven_emitted = 1;
                            v_add(ctx, C30E_V_FK_CLOCK_SCOPE_UNPROVEN,
                                  C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION, i,
                                  h->producer_id, h->producer_sequence,
                                  h->task_id, C30E_V_CLOCK_SCOPE_RUN);
                        }
                        v_tpair(ctx, ev.gpu.gpu_start_ns, ev.gpu.gpu_end_ns,
                                err, exec_origin_ok, err_ok, direct, i,
                                h->producer_id, h->producer_sequence,
                                h->task_id, 4);
                    }
                }
            }
        }
    }

    /* Task lifecycle state constraints. Numeric enum order is never used. */
    {
        uint32_t cancel = 1u << (C30E_TASK_CANCELLED - C30E_TASK_CREATED);
        uint32_t complete = 1u << (C30E_TASK_COMPLETED - C30E_TASK_CREATED);
        int enforceable_requested =
            (p->lifecycle_rule_mask &
             (C30E_V_LIFE_RULE_BEGIN_BEFORE_END |
              C30E_V_LIFE_RULE_END_BEFORE_COMPLETED |
              C30E_V_LIFE_RULE_BEGIN_BEFORE_TERMINAL |
              C30E_V_LIFE_RULE_GPU_COMPLETE_DISCARD_EXCL)) != 0;
        if (enforceable_requested)
            v_add(ctx, C30E_V_FK_TEMPORAL_COVERAGE_MISSING,
                  C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, SIZE_MAX,
                  0, 0, 0, p->lifecycle_rule_mask);
        for (size_t n = 0; n < node_count; n++) {
            uint32_t sd = task_times[n].direct_states;
            uint32_t si = task_times[n].inferred_states;
            if ((p->lifecycle_rule_mask & C30E_V_LIFE_RULE_CANCEL_COMPLETED_EXCL) &&
                (sd & cancel) && (sd & complete))
                v_add(ctx, C30E_V_FK_LIFECYCLE_TEMPORAL_CONFLICT,
                      C30E_V_SEV_ERROR, C30E_V_BASIS_OBSERVED, SIZE_MAX,
                      0, 0, task_nodes[n].task_id, C30E_TASK_CANCELLED);
            if (((sd | si) & cancel) && ((sd | si) & complete) &&
                !(sd & cancel && sd & complete))
                v_add(ctx, C30E_V_FK_LIFECYCLE_TEMPORAL_UNCERTAIN,
                      C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, SIZE_MAX,
                      0, 0, task_nodes[n].task_id, C30E_TASK_CANCELLED);
        }
    }

    /* Command-scoped GPU state facts require a complete, nonconflicting
     * identity. Inferred states never satisfy observed-state coverage. */
    {
        uint16_t completed = (uint16_t)(1u << (C30E_GPU_COMPLETED - C30E_GPU_ENCODE));
        uint16_t published = (uint16_t)(1u << (C30E_GPU_PUBLISHED - C30E_GPU_ENCODE));
        uint16_t consumed = (uint16_t)(1u << (C30E_GPU_CONSUMED - C30E_GPU_ENCODE));
        uint16_t discarded = (uint16_t)(1u << (C30E_GPU_DISCARDED - C30E_GPU_ENCODE));
        uint16_t errored = (uint16_t)(1u << (C30E_GPU_ERROR - C30E_GPU_ENCODE));
        uint16_t refused = (uint16_t)(1u << (C30E_GPU_REFUSED - C30E_GPU_ENCODE));
        uint16_t terminal = discarded | errored | refused;
        int coverage_emitted = 0;
        for (size_t k = 0; k < gpu_n; k++) {
            const v_gpu_slot *s = &gpu_table[k];
            uint16_t direct, all;
            int terminal_direct;
            if (!s->occupied || s->identity_conflict) continue;
            direct = s->states_direct;
            all = (uint16_t)(direct | s->states_inferred);
            terminal_direct = (direct & terminal) != 0;
            if (!coverage_emitted &&
                (p->gpu_rule_mask &
                 (C30E_V_GPU_RULE_COMPLETED_PUBLISHED |
                  C30E_V_GPU_RULE_PUBLISHED_CONSUMED |
                  C30E_V_GPU_RULE_TERMINAL_EXCL)) != 0 &&
                all != 0 && direct == 0) {
                coverage_emitted = 1;
                v_add(ctx, C30E_V_FK_TEMPORAL_COVERAGE_MISSING,
                      C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, SIZE_MAX,
                      0, 0, s->command_id, all);
            }
            if ((p->gpu_rule_mask & C30E_V_GPU_RULE_TERMINAL_EXCL) &&
                (direct & discarded) && (direct & consumed))
                v_add(ctx, C30E_V_FK_GPU_LIFECYCLE_CONFLICT,
                      C30E_V_SEV_ERROR, C30E_V_BASIS_OBSERVED, SIZE_MAX,
                      0, 0, s->command_id, C30E_GPU_DISCARDED);
            if (!coverage_emitted &&
                ((p->gpu_rule_mask & C30E_V_GPU_RULE_TERMINAL_EXCL) &&
                 (all & discarded) && (all & consumed) &&
                 (!(direct & discarded) || !(direct & consumed)))) {
                coverage_emitted = 1;
                v_add(ctx, C30E_V_FK_TEMPORAL_COVERAGE_MISSING,
                      C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, SIZE_MAX,
                      0, 0, s->command_id, all);
            }
            if (!coverage_emitted &&
                (((p->gpu_rule_mask & C30E_V_GPU_RULE_COMPLETED_PUBLISHED) &&
                  (all & (completed | published)) &&
                  !terminal_direct &&
                  (!(direct & completed) || !(direct & published))) ||
                 ((p->gpu_rule_mask & C30E_V_GPU_RULE_PUBLISHED_CONSUMED) &&
                  (all & (published | consumed)) &&
                  !terminal_direct &&
                  (!(direct & published) || !(direct & consumed))))) {
                coverage_emitted = 1;
                v_add(ctx, C30E_V_FK_TEMPORAL_COVERAGE_MISSING,
                      C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, SIZE_MAX,
                      0, 0, s->command_id, all);
            }
        }
    }
    return 0;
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
    v_task_slot *task_table = NULL;
    v_context_slot *context_table = NULL;
    v_parent_observation *parent_observations = NULL;
    v_task_node *task_nodes = NULL;
    v_edge_slot *edge_table = NULL;
    v_edge_slot *expected_edge_table = NULL;
    v_dep_edge *dep_edges = NULL;
    uint8_t *record_valid = NULL;
    v_task_time *task_times = NULL;
    v_gpu_slot *gpu_table = NULL;
    size_t *node_in = NULL, *node_queue = NULL;
    size_t *edge_in = NULL, *edge_queue = NULL;
    size_t obs_n = 0, exp_n = 0, pstate_n = 0, mask_obs, mask_exp, mask_pstate;
    size_t task_n = 0, task_mask = 0, node_count = 0, direct_task_count = 0;
    size_t context_n = 0, context_mask = 0, parent_count = 0;
    size_t edge_n = 0, edge_mask = 0, edge_count = 0;
    size_t gpu_n = 0, gpu_mask = 0;
    size_t npairs = 0;
    uint64_t scratch = 0, bytes_total = 0;
    int have_prov = 0, provenance_usable = 0, prov_flags_valid = 0;
    int task_coverage_usable = 0;
    int prov_snapshot_supported = 0, prov_run_ok = 0, prov_source_ok = 0;
    int order_guaranteed = 0, no_wrap_evidence = 0;
    int expectations_present = 0, expectations_independent = 0;
    int expectations_declared = 0, empty_declared = 0;
    int stats_present = 0, stats_run_ok = 0, snapshot_final = 0;
    int snapshot_accounting_usable = 0;
    int source_source_id_nonzero = 0;

    if (report == NULL) return C30E_V_BAD_ARGUMENT;
    v_reset_report(report);
    report->api_status = C30E_V_BAD_ARGUMENT;
    ctx.rep = report;
    ctx.decisive = ctx.incomplete = ctx.uncertain = ctx.dim_bad = 0;
    ctx.finding_unqualified_dimensions = 0;
    ctx.loss_unqualified = 0;
    ctx.relationship_unqualified = 0;
    ctx.relationship_bad = 0;
    ctx.clock_unqualified = 0;
    ctx.clock_bad = 0;
    ctx.interrupted = 0;
    ctx.accounting_authority = 0;
    ctx.footage_scope_authority = 0;
    ctx.reconciliation_done = 0;
    ctx.reconciliation_match = 0;
    ctx.conservation_evaluated = 0;
    ctx.conservation_applicable = 0;
    ctx.conservation_qualified = 0;
    ctx.completeness_candidate = 0;
    ctx.final_decision_pending = 0;

    if (in == NULL) return C30E_V_BAD_ARGUMENT;
    if (in->contract_version != C30E_V_CONTRACT_VERSION) return C30E_V_BAD_ARGUMENT;
    if (in->profile == NULL || in->profile_length != sizeof(*in->profile))
        return C30E_V_BAD_ARGUMENT;
    if (in->manifest == NULL || in->manifest_length != sizeof(*in->manifest))
        return C30E_V_BAD_ARGUMENT;
    if (in->event_count != 0 && in->events == NULL) return C30E_V_BAD_ARGUMENT;
    if (in->expected_count != 0 && in->expected == NULL) return C30E_V_BAD_ARGUMENT;
    if (in->root_task_count != 0 && in->root_task_ids == NULL)
        return C30E_V_BAD_ARGUMENT;
    if (in->expected_parent_count != 0 && in->expected_parents == NULL)
        return C30E_V_BAD_ARGUMENT;
    if (in->expected_dependency_count != 0 && in->expected_dependencies == NULL)
        return C30E_V_BAD_ARGUMENT;
    if (in->stats != NULL && in->stats_length != sizeof(*in->stats))
        return C30E_V_BAD_ARGUMENT;
    if (in->provenance != NULL &&
        in->provenance_length != sizeof(*in->provenance))
        return C30E_V_BAD_ARGUMENT;
    if (in->stats_run_id != NULL &&
        in->stats_run_id_length != C30E_CCTV_RUN_ID_BYTES)
        return C30E_V_BAD_ARGUMENT;

    if (in->event_count > C30E_V_MAX_EVENTS ||
        in->expected_count > C30E_V_MAX_EXPECTED ||
        in->root_task_count > C30E_V_MAX_TASK_NODES ||
        in->expected_parent_count > C30E_V_MAX_RELATIONSHIPS ||
        in->expected_dependency_count > C30E_V_MAX_RELATIONSHIPS) {
        v_add(&ctx, C30E_V_FK_LIMIT_EXCEEDED, C30E_V_SEV_WARNING,
              C30E_V_BASIS_INFERENCE, SIZE_MAX, 0, 0, 0,
              in->event_count > C30E_V_MAX_EVENTS ? in->event_count
                                                  : in->expected_count);
        report->api_status = status = C30E_V_LIMIT;
        v_finalize(&ctx);
        return status;
    }
    if ((in->timing_availability == NULL &&
         in->timing_availability_count != 0) ||
        (in->timing_availability != NULL &&
         in->timing_availability_count != in->event_count))
        return C30E_V_BAD_ARGUMENT;

    p = in->profile;
    if (p->version != C30E_V_PROFILE_VERSION ||
        p->schema_version == 0 || p->supported_family_mask == 0 ||
        (p->wrap_policy != C30E_V_WRAP_UNKNOWN &&
         p->wrap_policy != C30E_V_WRAP_NONWRAPPING_SCOPE) ||
        p->require_expectations > 1 || p->require_snapshot > 1 ||
         p->expectations_complete > 1 ||
        (p->required_dimensions & ~C30E_V_ALL_DEFINED_DIMENSIONS) != 0 ||
        p->parent_absence_mode > C30E_V_PARENT_EXTERNAL_ROOTS ||
        p->cross_scope_policy > C30E_V_CROSS_SCOPE_PERMITTED ||
        p->task_coverage > C30E_V_REL_COVERAGE_PARTIAL ||
        p->parent_coverage > C30E_V_REL_COVERAGE_PARTIAL ||
        p->dependency_coverage > C30E_V_REL_COVERAGE_PARTIAL ||
        p->task_existence_family_mask !=
            (1u << (C30E_EV_TASK - 1)) ||
        (p->task_required_lifecycle_mask & ~0x7FFu) != 0 ||
        p->clock_scope > C30E_V_CLOCK_SCOPE_RUN ||
        (p->supported_clock_domains & ~C30E_V_CLOCK_DOMAIN_ALL) != 0 ||
        p->validity_policy > C30E_V_VALIDITY_UNSPECIFIED ||
        p->gpu_timing_policy > C30E_V_GPU_TIMING_REQUIRED ||
        p->clock_error_policy > C30E_V_CLOCK_ERROR_REQUIRED ||
        p->require_temporal_lifecycle > 1 ||
        p->accounting_policy > C30E_V_ACCOUNTING_REQUIRED ||
        p->footage_scope > C30E_V_FOOTAGE_SCOPE_DECLARED_SUBSET ||
        p->drop_epoch_policy > C30E_V_DROP_EPOCH_CONSISTENCY) {
        v_add(&ctx, C30E_V_FK_UNSUPPORTED_PROFILE, C30E_V_SEV_ERROR,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, p->version);
        report->api_status = status = C30E_V_BAD_ARGUMENT;
        v_finalize(&ctx);
        return status;
    }
    if (in->root_task_count != 0 &&
        p->parent_absence_mode != C30E_V_PARENT_EXTERNAL_ROOTS) {
        v_add(&ctx, C30E_V_FK_UNSUPPORTED_PROFILE, C30E_V_SEV_ERROR,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0,
              in->root_task_count);
        report->api_status = status = C30E_V_BAD_ARGUMENT;
        v_finalize(&ctx);
        return status;
    }

    /* Relationship dimension is unqualified unless both parent and dependency
     * coverage are COMPLETE (with expected relationships provided and matched). */
    if (p->parent_coverage == C30E_V_REL_COVERAGE_UNKNOWN ||
        p->parent_coverage == C30E_V_REL_COVERAGE_PARTIAL ||
        p->dependency_coverage == C30E_V_REL_COVERAGE_UNKNOWN ||
        p->dependency_coverage == C30E_V_REL_COVERAGE_PARTIAL)
        ctx.relationship_unqualified = 1;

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
            prov->empty_expectations_declared <= 1 &&
            prov->relationship_expectations_independent <= 1 &&
            prov->task_existence_independent <= 1 &&
            prov->clock_scope_comparable <= 1 &&
            prov->gpu_timing_origin_qualified <= 1 &&
            prov->clock_error_qualified <= 1 &&
            prov->cpu_timing_origin_qualified <= 1 &&
            prov->gpu_execution_origin_qualified <= 1 &&
            prov->accounting_counters_trusted <= 1 &&
            prov->accounting_scope_established <= 1 &&
            prov->drop_epoch_scope_qualified <= 1 &&
            prov->accounting_capture_coherent <= 1 &&
            prov->accounting_no_counter_wrap <= 1;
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
    task_coverage_usable =
        provenance_usable && prov->task_existence_independent &&
        (p->task_coverage == C30E_V_REL_COVERAGE_EMPTY ||
         p->task_coverage == C30E_V_REL_COVERAGE_COMPLETE);
    if (p->task_coverage == C30E_V_REL_COVERAGE_UNKNOWN ||
        p->task_coverage == C30E_V_REL_COVERAGE_PARTIAL) {
        v_add(&ctx, C30E_V_FK_TASK_COVERAGE_MISSING, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, p->task_coverage);
        ctx.relationship_unqualified = 1;
    } else if (!task_coverage_usable) {
        v_add(&ctx, C30E_V_FK_TASK_COVERAGE_UNQUALIFIED,
              C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION,
              SIZE_MAX, 0, 0, 0, p->task_coverage);
        ctx.relationship_unqualified = 1;
    }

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
        v_pow2_at_least(in->event_count * 2, &pstate_n) != 0 ||
        v_pow2_at_least(in->event_count * 2, &context_n) != 0 ||
        v_pow2_at_least(C30E_V_MAX_TASK_NODES * 2u, &task_n) != 0 ||
        v_pow2_at_least(C30E_V_MAX_RELATIONSHIP_LINKS * 2u, &edge_n) != 0 ||
        v_pow2_at_least(in->event_count * 2, &gpu_n) != 0)
        goto limit;
    scratch = 0;
    if (v_scratch_add(&scratch, obs_n, sizeof(*obs)) != 0 ||
        v_scratch_add(&scratch, exp_n, sizeof(*exp)) != 0 ||
        v_scratch_add(&scratch, pstate_n, sizeof(*pstate)) != 0 ||
        v_scratch_add(&scratch, context_n, sizeof(*context_table)) != 0 ||
        v_scratch_add(&scratch, in->event_count, sizeof(*pairs)) != 0 ||
        v_scratch_add(&scratch, in->event_count,
                      sizeof(*parent_observations)) != 0 ||
        v_scratch_add(&scratch, in->event_count, sizeof(*record_valid)) != 0 ||
        v_scratch_add(&scratch, task_n, sizeof(*task_table)) != 0 ||
        v_scratch_add(&scratch, C30E_V_MAX_TASK_NODES,
                      sizeof(*task_nodes)) != 0 ||
        v_scratch_add(&scratch, edge_n, sizeof(*edge_table)) != 0 ||
        v_scratch_add(&scratch, edge_n, sizeof(*expected_edge_table)) != 0 ||
        v_scratch_add(&scratch, C30E_V_MAX_RELATIONSHIP_LINKS,
                      sizeof(*dep_edges)) != 0 ||
        v_scratch_add(&scratch, C30E_V_MAX_TASK_NODES,
                      sizeof(*node_in)) != 0 ||
        v_scratch_add(&scratch, C30E_V_MAX_TASK_NODES,
                      sizeof(*node_queue)) != 0 ||
        v_scratch_add(&scratch, C30E_V_MAX_RELATIONSHIP_LINKS,
                      sizeof(*edge_in)) != 0 ||
        v_scratch_add(&scratch, C30E_V_MAX_RELATIONSHIP_LINKS,
                      sizeof(*edge_queue)) != 0 ||
        /* Task-state and command identity aggregates share the one ceiling. */
        v_scratch_add(&scratch, C30E_V_MAX_TASK_NODES,
                      sizeof(*task_times)) != 0 ||
        v_scratch_add(&scratch, gpu_n, sizeof(*gpu_table)) != 0)
        goto limit;
    if (scratch > C30E_V_MAX_SCRATCH_BYTES) {
        v_add(&ctx, C30E_V_FK_TEMPORAL_LIMIT, C30E_V_SEV_WARNING,
              C30E_V_BASIS_INFERENCE, SIZE_MAX, 0, 0, 0, scratch);
        goto limit;
    }

    obs = (v_obs_slot *)calloc(obs_n, sizeof(*obs));
    pstate = (v_prod_slot *)calloc(pstate_n, sizeof(*pstate));
    context_table = (v_context_slot *)calloc(context_n, sizeof(*context_table));
    parent_observations = in->event_count
        ? (v_parent_observation *)calloc(in->event_count, sizeof(*parent_observations))
        : NULL;
    record_valid = in->event_count
        ? (uint8_t *)calloc(in->event_count, sizeof(*record_valid))
        : NULL;
    task_table = (v_task_slot *)calloc(task_n, sizeof(*task_table));
    task_nodes = (v_task_node *)calloc(C30E_V_MAX_TASK_NODES, sizeof(*task_nodes));
    edge_table = (v_edge_slot *)calloc(edge_n, sizeof(*edge_table));
    expected_edge_table =
        (v_edge_slot *)calloc(edge_n, sizeof(*expected_edge_table));
    dep_edges = (v_dep_edge *)calloc(C30E_V_MAX_RELATIONSHIP_LINKS, sizeof(*dep_edges));
    node_in = (size_t *)calloc(C30E_V_MAX_TASK_NODES, sizeof(*node_in));
    node_queue = (size_t *)calloc(C30E_V_MAX_TASK_NODES, sizeof(*node_queue));
    edge_in = (size_t *)calloc(C30E_V_MAX_RELATIONSHIP_LINKS, sizeof(*edge_in));
    edge_queue = (size_t *)calloc(C30E_V_MAX_RELATIONSHIP_LINKS, sizeof(*edge_queue));
    if (exp_n != 0) exp = (v_exp_slot *)calloc(exp_n, sizeof(*exp));
    if (in->event_count != 0) pairs = (v_pair *)calloc(in->event_count, sizeof(*pairs));
    task_times = (v_task_time *)calloc(C30E_V_MAX_TASK_NODES, sizeof(*task_times));
    gpu_table = (v_gpu_slot *)calloc(gpu_n, sizeof(*gpu_table));
    if (obs == NULL || pstate == NULL || context_table == NULL ||
        (in->event_count != 0 && (parent_observations == NULL ||
                                  record_valid == NULL)) ||
        task_table == NULL || task_nodes == NULL || edge_table == NULL ||
        expected_edge_table == NULL ||
        dep_edges == NULL || node_in == NULL ||
        node_queue == NULL || edge_in == NULL || edge_queue == NULL ||
        (exp_n != 0 && exp == NULL) ||
        (in->event_count != 0 && pairs == NULL) ||
        task_times == NULL || gpu_table == NULL)
        goto limit;
    mask_obs = obs_n - 1;
    mask_exp = exp_n - 1;
    mask_pstate = pstate_n - 1;
    context_mask = context_n - 1;
    task_mask = task_n - 1;
    edge_mask = edge_n - 1;
    gpu_mask = gpu_n - 1;

    /* ---- Pass 1: record validation, identity indexing, order checks ------- */
    for (size_t i = 0; i < in->event_count; i++) {
        const c30e_v_event_view *view = &in->events[i];
        c30e_cctv_event_header hdr;
        size_t fam_size, slot = 0;
        int graph_admissible = 1;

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

        if (hdr.event_family == C30E_EV_TASK) {
            c30e_cctv_event task_ev;
            memset(&task_ev, 0, sizeof(task_ev));
            if (v_copy_event(view, &task_ev) != 0) {
                v_add(&ctx, C30E_V_FK_MALFORMED_INPUT, C30E_V_SEV_ERROR,
                      C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                      hdr.producer_sequence, hdr.task_id, 0);
                graph_admissible = 0;
            }
            if (graph_admissible &&
                (task_ev.task.task_state < C30E_TASK_CREATED ||
                 task_ev.task.task_state > C30E_TASK_GPU_DISCARDED)) {
                v_add(&ctx, C30E_V_FK_TASK_STATE_INVALID, C30E_V_SEV_ERROR,
                      C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                      hdr.producer_sequence, hdr.task_id,
                      task_ev.task.task_state);
                graph_admissible = 0;
            }
            if (hdr.observation_grade < C30E_GRADE_DIRECT ||
                hdr.observation_grade > C30E_GRADE_UNAVAILABLE) {
                v_add(&ctx, C30E_V_FK_MALFORMED_INPUT, C30E_V_SEV_ERROR,
                      C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                      hdr.producer_sequence, hdr.task_id,
                      hdr.observation_grade);
                graph_admissible = 0;
            }
        }

        if (view->length > UINT64_MAX - bytes_total) {
            v_add(&ctx, C30E_V_FK_MALFORMED_INPUT, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                  hdr.producer_sequence, hdr.task_id, 0);
            continue;
        }
        bytes_total += view->length;

        record_valid[i] = (uint8_t)graph_admissible;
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
                    if (conflict && slot < in->event_count)
                        record_valid[slot] = 0;
                    record_valid[i] = 0;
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
                    if (slot < in->event_count)
                        record_valid[slot] = 0;
                    record_valid[i] = 0;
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
                if (no_wrap_evidence) {
                    v_add(&ctx, C30E_V_FK_ORDER_VIOLATION, C30E_V_SEV_ERROR,
                          C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                          hdr.producer_sequence, hdr.task_id, last);
                    record_valid[i] = 0;
                } else {
                    v_add(&ctx, C30E_V_FK_AMBIGUOUS_WRAP, C30E_V_SEV_WARNING,
                          C30E_V_BASIS_INFERENCE, i, hdr.producer_id,
                          hdr.producer_sequence, hdr.task_id, last);
                    record_valid[i] = 0;
                }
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

    /* ---- E2.2c validated-record graph construction ------------------------ */
    for (size_t i = 0; i < in->event_count; i++) {
        c30e_cctv_event ev;
        if (!record_valid[i] || v_copy_event(&in->events[i], &ev) != 0)
            continue;
        c30e_cctv_event_header *h = &ev.hdr;
        if (h->event_family == C30E_EV_TASK) {
            if (h->task_id == 0) {
                v_add(&ctx, C30E_V_FK_TASK_EXISTENCE_MISSING,
                      C30E_V_SEV_ERROR, C30E_V_BASIS_OBSERVED, i,
                      h->producer_id, h->producer_sequence, 0, 0);
                continue;
            }
            size_t ni = 0;
            int tr = v_task_find(task_table, task_n, task_mask, h->task_id, &ni);
            if (tr < 0) goto budget_fail;
            if (tr == 1) {
                if (node_count >= C30E_V_MAX_TASK_NODES) goto limit;
                ni = node_count++;
                task_nodes[ni].task_id = h->task_id;
                task_nodes[ni].parent_index = SIZE_MAX;
                task_nodes[ni].first_out = SIZE_MAX;
                task_nodes[ni].first_in = SIZE_MAX;
                task_nodes[ni].next_out = SIZE_MAX;
                if (v_task_insert(task_table, task_n, task_mask,
                                  h->task_id, ni) != 0)
                    goto budget_fail;
            }
            v_task_node *tn = &task_nodes[ni];
            if (h->observation_grade < C30E_GRADE_DIRECT ||
                h->observation_grade > C30E_GRADE_UNAVAILABLE) {
                v_add(&ctx, C30E_V_FK_MALFORMED_INPUT, C30E_V_SEV_ERROR,
                      C30E_V_BASIS_OBSERVED, i, h->producer_id,
                      h->producer_sequence, h->task_id,
                      h->observation_grade);
            } else {
                uint8_t evidence = v_task_grade(h->observation_grade);
                tn->existence_evidence_mask |= (uint8_t)(1u << evidence);
                if (evidence == C30E_V_EDGE_EVIDENCE_OBSERVED) {
                    uint32_t state_bit = 1u << (ev.task.task_state - 1u);
                    tn->lifecycle_seen |= state_bit;
                    int cr = v_context_insert(
                        context_table, context_n, context_mask, h->task_id,
                        h->request_id, h->forward_id, ni);
                    if (cr < 0) goto budget_fail;
                    if (cr == 0) {
                        tn->context_count++;
                        if (tn->context_count > 1) {
                            tn->context_conflict = 1;
                            v_add(&ctx, C30E_V_FK_TASK_CONTEXT_CONFLICT,
                                  C30E_V_SEV_WARNING, C30E_V_BASIS_OBSERVED, i,
                                  h->producer_id, h->producer_sequence,
                                  h->task_id, tn->context_count);
                        }
                    }
                } else {
                    ctx.relationship_unqualified = 1;
                    if (evidence == C30E_V_EDGE_EVIDENCE_INFERRED) {
                        tn->lifecycle_inferred_seen |=
                            1u << (ev.task.task_state - 1u);
                    }
                }
                if (parent_count + edge_count >= C30E_V_MAX_RELATIONSHIP_LINKS)
                    goto limit;
                v_parent_observation *po =
                    &parent_observations[parent_count++];
                po->task_index = ni;
                po->source_index = i;
                po->parent_task_id = h->parent_task_id;
                memcpy(po->request_id, h->request_id, sizeof(po->request_id));
                po->forward_id = h->forward_id;
                po->evidence = evidence;
                if (evidence == C30E_V_EDGE_EVIDENCE_OBSERVED &&
                    tn->parent_assigned &&
                    tn->parent_task_id != h->parent_task_id) {
                    tn->parent_conflict = 1;
                    v_add(&ctx, C30E_V_FK_PARENT_CONFLICT, C30E_V_SEV_ERROR,
                          C30E_V_BASIS_OBSERVED, i, h->producer_id,
                          h->producer_sequence, h->task_id, h->parent_task_id);
                } else if (evidence == C30E_V_EDGE_EVIDENCE_OBSERVED &&
                           !tn->parent_assigned) {
                    tn->parent_assigned = 1;
                    tn->parent_task_id = h->parent_task_id;
                }
                if (evidence == C30E_V_EDGE_EVIDENCE_INFERRED) {
                    if (tn->inferred_parent_assigned &&
                        tn->inferred_parent_task_id != h->parent_task_id) {
                        tn->inferred_parent_conflict = 1;
                        v_add(&ctx, C30E_V_FK_PARENT_CONFLICT,
                              C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, i,
                              h->producer_id, h->producer_sequence, h->task_id,
                              h->parent_task_id);
                    } else if (!tn->inferred_parent_assigned) {
                        tn->inferred_parent_assigned = 1;
                        tn->inferred_parent_task_id = h->parent_task_id;
                    }
                    if (tn->parent_assigned &&
                        tn->parent_task_id != h->parent_task_id) {
                        tn->inferred_parent_conflict = 1;
                        v_add(&ctx, C30E_V_FK_PARENT_CONFLICT,
                              C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, i,
                              h->producer_id, h->producer_sequence, h->task_id,
                              h->parent_task_id);
                    }
                }
                if (evidence == C30E_V_EDGE_EVIDENCE_OBSERVED &&
                    tn->inferred_parent_assigned &&
                    tn->inferred_parent_task_id != h->parent_task_id) {
                    tn->inferred_parent_conflict = 1;
                    v_add(&ctx, C30E_V_FK_PARENT_CONFLICT,
                          C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, i,
                          h->producer_id, h->producer_sequence, h->task_id,
                          tn->inferred_parent_task_id);
                }
            }
        } else if (h->event_family == C30E_EV_EDGE) {
            c30e_cctv_edge_event *edge = &ev.edge;
            uint8_t evidence = 0;
            if (edge->edge_type < C30E_EDGE_DATA ||
                edge->edge_type > C30E_EDGE_POLICY ||
                v_edge_grade(h->observation_grade, edge->observed,
                             &evidence) != 0) {
                v_add(&ctx, C30E_V_FK_EDGE_EVIDENCE_CONFLICT,
                      C30E_V_SEV_ERROR, C30E_V_BASIS_OBSERVED, i,
                      h->producer_id, h->producer_sequence, h->task_id,
                      edge->edge_type);
                continue;
            }
            if (evidence != C30E_V_EDGE_EVIDENCE_OBSERVED)
                ctx.relationship_unqualified = 1;
            if (parent_count + edge_count >= C30E_V_MAX_RELATIONSHIP_LINKS)
                goto limit;
            size_t ei = edge_count++;
            dep_edges[ei].source_index = i;
            dep_edges[ei].predecessor = SIZE_MAX;
            dep_edges[ei].successor = SIZE_MAX;
            dep_edges[ei].edge_type = edge->edge_type;
            dep_edges[ei].evidence = evidence;
            dep_edges[ei].next_out = SIZE_MAX;
            dep_edges[ei].next_in = SIZE_MAX;
            dep_edges[ei].predecessor_task_id = edge->predecessor_task_id;
            dep_edges[ei].successor_task_id = edge->successor_task_id;
            memcpy(dep_edges[ei].edge_request_id, h->request_id,
                   sizeof(dep_edges[ei].edge_request_id));
            dep_edges[ei].edge_forward_id = h->forward_id;
        }
    }

    for (size_t i = 0; i < parent_count; i++) {
        v_parent_observation *po = &parent_observations[i];
        if (po->evidence != C30E_V_EDGE_EVIDENCE_INFERRED) continue;
        v_task_node *tn = &task_nodes[po->task_index];
        if ((tn->existence_evidence_mask &
             (1u << C30E_V_EDGE_EVIDENCE_OBSERVED)) == 0)
            continue;
        size_t context_index = 0;
        int cr = v_context_find(context_table, context_n, context_mask,
                                tn->task_id, po->request_id, po->forward_id,
                                &context_index);
        if (cr < 0) goto budget_fail;
        if (cr == 1) {
            tn->context_uncertain = 1;
            v_add(&ctx, C30E_V_FK_TASK_CONTEXT_CONFLICT,
                  C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE,
                  po->source_index, 0, 0, tn->task_id, po->forward_id);
            ctx.relationship_unqualified = 1;
        }
    }

    for (size_t i = 0; i < node_count; i++) {
        v_task_node *tn = &task_nodes[i];
        int established =
            (tn->existence_evidence_mask &
             (1u << C30E_V_EDGE_EVIDENCE_OBSERVED)) != 0;
        if (established) direct_task_count++;
        if (!established) {
            v_add(&ctx, C30E_V_FK_TASK_EXISTENCE_UNRESOLVED,
                  C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE,
                  SIZE_MAX, 0, 0, tn->task_id,
                  tn->existence_evidence_mask);
            ctx.relationship_unqualified = 1;
        }
        uint32_t missing = p->task_required_lifecycle_mask &
                           ~tn->lifecycle_seen;
        if (established && missing) {
            v_add(&ctx, C30E_V_FK_TASK_LIFECYCLE_COVERAGE_MISSING,
                  C30E_V_SEV_WARNING,
                  (tn->lifecycle_inferred_seen & missing) != 0
                      ? C30E_V_BASIS_INFERENCE : C30E_V_BASIS_ASSERTION,
                  SIZE_MAX, 0, 0, tn->task_id, missing);
            ctx.relationship_unqualified = 1;
        }
        tn->first_out = SIZE_MAX;
        tn->first_in = SIZE_MAX;
        tn->next_out = SIZE_MAX;
        tn->parent_index = SIZE_MAX;
        node_in[i] = 0;
    }
    if (p->task_coverage == C30E_V_REL_COVERAGE_EMPTY && node_count != 0) {
        int empty_conflict_decisive =
            task_coverage_usable && direct_task_count != 0;
        v_add(&ctx, C30E_V_FK_TASK_COVERAGE_CONFLICT,
              empty_conflict_decisive ? C30E_V_SEV_ERROR : C30E_V_SEV_WARNING,
              direct_task_count != 0 ? C30E_V_BASIS_OBSERVED
                                     : C30E_V_BASIS_INFERENCE,
              SIZE_MAX, 0, 0, 0, node_count);
        ctx.relationship_unqualified = 1;
    }

    if (p->parent_absence_mode == C30E_V_PARENT_EXTERNAL_ROOTS) {
        for (size_t i = 0; i < in->root_task_count; i++) {
            uint64_t root = in->root_task_ids[i];
            size_t ri = 0;
            if (root == 0) {
                v_add(&ctx, C30E_V_FK_EXTERNAL_ROOT_NOT_DECLARED,
                      C30E_V_SEV_ERROR, C30E_V_BASIS_ASSERTION,
                      SIZE_MAX, 0, 0, 0, i);
                continue;
            }
            int rr = v_task_find(task_table, task_n, task_mask, root, &ri);
            if (rr < 0) goto budget_fail;
            if (rr == 1) {
                v_add(&ctx, C30E_V_FK_EXTERNAL_ROOT_NOT_DECLARED,
                      C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION,
                      SIZE_MAX, 0, 0, root, 0);
                continue;
            }
            if ((task_nodes[ri].existence_evidence_mask &
                 (1u << C30E_V_EDGE_EVIDENCE_OBSERVED)) == 0) {
                v_add(&ctx, C30E_V_FK_EXTERNAL_ROOT_NOT_DECLARED,
                      C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE,
                      SIZE_MAX, 0, 0, root, 0);
                continue;
            }
            task_nodes[ri].external_root_declared = 1;
        }
    }

    for (size_t i = 0; i < parent_count; i++) {
        v_parent_observation *po = &parent_observations[i];
        v_task_node *child = &task_nodes[po->task_index];
        uint64_t parent_id = po->parent_task_id;
        if (po->evidence != C30E_V_EDGE_EVIDENCE_OBSERVED)
            ctx.relationship_unqualified = 1;
        if (po->evidence == C30E_V_EDGE_EVIDENCE_UNAVAILABLE) {
            v_add(&ctx, parent_id == 0
                          ? C30E_V_FK_PARENT_ABSENCE_UNRESOLVED
                          : C30E_V_FK_PARENT_AMBIGUOUS,
                  C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE,
                  po->source_index, 0, 0, child->task_id, parent_id);
            if (parent_id != 0 && parent_id != child->task_id) {
                size_t candidate_parent = 0;
                int candidate_rc = v_task_find(
                    task_table, task_n, task_mask, parent_id, &candidate_parent);
                if (candidate_rc < 0) goto budget_fail;
                if (candidate_rc == 0) po->admitted = 1;
            }
            continue;
        }
        if ((child->existence_evidence_mask &
             (1u << C30E_V_EDGE_EVIDENCE_OBSERVED)) == 0) {
            ctx.relationship_unqualified = 1;
            continue;
        }
        if (parent_id == 0) {
            if (po->evidence == C30E_V_EDGE_EVIDENCE_INFERRED) {
                v_add(&ctx, C30E_V_FK_PARENT_ABSENCE_UNRESOLVED,
                      C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE,
                      po->source_index, 0, 0, child->task_id, 0);
                ctx.relationship_unqualified = 1;
                continue;
            }
            if (p->parent_absence_mode == C30E_V_PARENT_ZERO_UNRESOLVED) {
                v_add(&ctx, C30E_V_FK_PARENT_ABSENCE_UNRESOLVED,
                      C30E_V_SEV_WARNING,
                      po->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                          ? C30E_V_BASIS_OBSERVED : C30E_V_BASIS_INFERENCE,
                      po->source_index, 0, 0, child->task_id, 0);
                ctx.relationship_unqualified = 1;
            } else if (p->parent_absence_mode == C30E_V_PARENT_EXTERNAL_ROOTS &&
                       !child->external_root_declared) {
                v_add(&ctx, C30E_V_FK_EXTERNAL_ROOT_NOT_DECLARED,
                      C30E_V_SEV_ERROR, C30E_V_BASIS_ASSERTION,
                      po->source_index, 0, 0, child->task_id, 0);
            }
            continue;
        }
        if (parent_id == child->task_id) {
            v_add(&ctx, C30E_V_FK_PARENT_SELF,
                  po->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                      ? C30E_V_SEV_ERROR : C30E_V_SEV_WARNING,
                  po->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                      ? C30E_V_BASIS_OBSERVED : C30E_V_BASIS_INFERENCE,
                  po->source_index, 0, 0,
                  child->task_id, parent_id);
            continue;
        }
        size_t pi = 0;
        int pr = v_task_find(task_table, task_n, task_mask, parent_id, &pi);
        if (pr < 0) goto budget_fail;
        if (pr == 1) {
            c30e_v_severity sev =
                (p->parent_coverage == C30E_V_REL_COVERAGE_COMPLETE ||
                 p->parent_coverage == C30E_V_REL_COVERAGE_EMPTY) &&
                task_coverage_usable &&
                po->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                    ? C30E_V_SEV_ERROR : C30E_V_SEV_WARNING;
            v_add(&ctx, C30E_V_FK_PARENT_MISSING, sev,
                  po->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                      ? C30E_V_BASIS_OBSERVED : C30E_V_BASIS_INFERENCE,
                  po->source_index, 0, 0,
                  child->task_id, parent_id);
            continue;
        }
        v_task_node *parent = &task_nodes[pi];
        if ((parent->existence_evidence_mask &
             (1u << C30E_V_EDGE_EVIDENCE_OBSERVED)) == 0) {
            v_add(&ctx, C30E_V_FK_PARENT_AMBIGUOUS, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_INFERENCE, po->source_index, 0, 0,
                  child->task_id, parent_id);
            ctx.relationship_unqualified = 1;
            continue;
        }
        if (child->context_conflict || child->context_uncertain ||
            parent->context_conflict || parent->context_uncertain) {
            v_add(&ctx, C30E_V_FK_PARENT_AMBIGUOUS, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_INFERENCE, po->source_index, 0, 0,
                  child->task_id, parent_id);
            ctx.relationship_unqualified = 1;
            continue;
        }
        int scope = v_scope_check(p->cross_scope_policy, child, parent,
                                  context_table, context_n, context_mask,
                                  po->request_id, po->forward_id);
        if (scope < 0) goto budget_fail;
        if (scope != 0) {
            v_add(&ctx, C30E_V_FK_CROSS_SCOPE_FORBIDDEN,
                  scope == 1 && po->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                      ? C30E_V_SEV_ERROR : C30E_V_SEV_WARNING,
                  scope == 1 && po->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                      ? C30E_V_BASIS_OBSERVED : C30E_V_BASIS_INFERENCE,
                  po->source_index, 0, 0, child->task_id, parent_id);
            ctx.relationship_unqualified = 1;
        }
        if (!child->parent_conflict && scope == 0 &&
            !(po->evidence == C30E_V_EDGE_EVIDENCE_INFERRED &&
              (child->inferred_parent_conflict ||
               (child->parent_assigned &&
                child->parent_task_id != parent_id)))) {
            po->admitted = 1;
            if (po->evidence != C30E_V_EDGE_EVIDENCE_UNAVAILABLE) {
                child->parent_index = pi;
                int er = v_edge_insert(
                    edge_table, edge_n, edge_mask, child->task_id, parent_id,
                    0, i, po->evidence, po->request_id, po->forward_id);
                if (er < 0) goto budget_fail;
                child->parent_evidence_mask |=
                    (uint8_t)(1u << po->evidence);
            }
        }
    }
    if (p->parent_absence_mode == C30E_V_PARENT_EXTERNAL_ROOTS) {
        for (size_t i = 0; i < node_count; i++) {
            v_task_node *tn = &task_nodes[i];
            if (tn->external_root_declared && tn->parent_assigned &&
                tn->parent_task_id != 0) {
                v_add(&ctx, C30E_V_FK_ROOT_PARENT_CONFLICT,
                      C30E_V_SEV_ERROR, C30E_V_BASIS_ASSERTION,
                      SIZE_MAX, 0, 0, tn->task_id, tn->parent_task_id);
            }
        }
    }

    /* Correctly initialize every adjacency head before inserting any child. */
    for (size_t i = 0; i < node_count; i++) {
        task_nodes[i].first_out = SIZE_MAX;
        node_in[i] = 0;
    }
    for (size_t i = 0; i < node_count; i++) {
        v_task_node *child = &task_nodes[i];
        if (child->parent_conflict || child->parent_index == SIZE_MAX ||
            (child->parent_evidence_mask &
             ((1u << C30E_V_EDGE_EVIDENCE_OBSERVED) |
              (1u << C30E_V_EDGE_EVIDENCE_INFERRED))) == 0)
            continue;
        v_task_node *parent = &task_nodes[child->parent_index];
        child->next_out = parent->first_out;
        parent->first_out = i;
        node_in[i]++;
    }
    {
        size_t qn = 0, processed = 0;
        for (size_t i = 0; i < node_count; i++)
            if (node_in[i] == 0) node_queue[qn++] = i;
        for (size_t q = 0; q < qn; q++) {
            size_t ni = node_queue[q];
            processed++;
            for (size_t ci = task_nodes[ni].first_out; ci != SIZE_MAX;
                 ci = task_nodes[ci].next_out)
                if (node_in[ci] > 0 && --node_in[ci] == 0)
                    node_queue[qn++] = ci;
        }
        if (processed != node_count) {
            int observed_cycle = v_containment_cycle(
                task_nodes, node_count, node_in, node_queue,
                (uint8_t)(1u << C30E_V_EDGE_EVIDENCE_OBSERVED));
            if (observed_cycle < 0) goto budget_fail;
            v_add(&ctx, C30E_V_FK_CONTAINMENT_CYCLE,
                  observed_cycle ? C30E_V_SEV_ERROR : C30E_V_SEV_WARNING,
                  observed_cycle ? C30E_V_BASIS_OBSERVED :
                                   C30E_V_BASIS_INFERENCE,
                  SIZE_MAX, 0, 0, 0, node_count - processed);
            ctx.relationship_unqualified = 1;
        }
    }

    if (p->parent_coverage == C30E_V_REL_COVERAGE_UNKNOWN ||
        p->parent_coverage == C30E_V_REL_COVERAGE_PARTIAL) {
        v_add(&ctx, C30E_V_FK_PARENT_COVERAGE_MISSING,
              C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION,
              SIZE_MAX, 0, 0, 0, p->parent_coverage);
        ctx.relationship_unqualified = 1;
    }

    int relationship_provenance =
        provenance_usable && prov->relationship_expectations_independent;
    if (!relationship_provenance &&
        (in->expected_parent_count != 0 ||
         in->expected_dependency_count != 0 ||
         p->parent_coverage == C30E_V_REL_COVERAGE_EMPTY ||
         p->parent_coverage == C30E_V_REL_COVERAGE_COMPLETE ||
         p->dependency_coverage == C30E_V_REL_COVERAGE_EMPTY ||
         p->dependency_coverage == C30E_V_REL_COVERAGE_COMPLETE)) {
        v_add(&ctx, C30E_V_FK_EXPECTED_PROVENANCE_WEAK, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 1);
        ctx.relationship_unqualified = 1;
    }

    memset(expected_edge_table, 0, edge_n * sizeof(*expected_edge_table));
    if ((p->parent_coverage == C30E_V_REL_COVERAGE_EMPTY &&
         in->expected_parent_count != 0) ||
        (p->dependency_coverage == C30E_V_REL_COVERAGE_EMPTY &&
         in->expected_dependency_count != 0)) {
        v_add(&ctx, C30E_V_FK_RELATIONSHIP_EXPECTATION_MALFORMED,
              C30E_V_SEV_ERROR, C30E_V_BASIS_ASSERTION,
              SIZE_MAX, 0, 0, 0, 0);
    }
    for (size_t i = 0; i < in->expected_parent_count; i++) {
        const c30e_v_expected_parent *ep = &in->expected_parents[i];
        if (ep->task_id == 0 || ep->parent_task_id == 0 ||
            ep->evidence > C30E_V_EDGE_EVIDENCE_UNAVAILABLE ||
            ep->scope_set != 1) {
            v_add(&ctx, C30E_V_FK_RELATIONSHIP_EXPECTATION_MALFORMED,
                  C30E_V_SEV_ERROR, C30E_V_BASIS_ASSERTION,
                  SIZE_MAX, 0, 0, ep->task_id, ep->parent_task_id);
            continue;
        }
        if (ep->evidence != C30E_V_EDGE_EVIDENCE_OBSERVED)
            ctx.relationship_unqualified = 1;
        size_t child_index = 0, parent_index = 0;
        int child_rc = v_task_find(task_table, task_n, task_mask,
                                   ep->task_id, &child_index);
        int parent_rc = v_task_find(task_table, task_n, task_mask,
                                    ep->parent_task_id, &parent_index);
        if (child_rc < 0 || parent_rc < 0) goto budget_fail;
        if (child_rc == 0 && parent_rc == 0 &&
            (task_nodes[child_index].existence_evidence_mask &
             (1u << C30E_V_EDGE_EVIDENCE_OBSERVED)) != 0 &&
            (task_nodes[parent_index].existence_evidence_mask &
             (1u << C30E_V_EDGE_EVIDENCE_OBSERVED)) != 0 &&
            !task_nodes[child_index].context_conflict &&
            !task_nodes[child_index].context_uncertain &&
            !task_nodes[parent_index].context_conflict &&
            !task_nodes[parent_index].context_uncertain) {
            int scope = v_scope_check(
                p->cross_scope_policy, &task_nodes[child_index],
                &task_nodes[parent_index], context_table, context_n,
                context_mask, ep->request_id, ep->forward_id);
            if (scope < 0) goto budget_fail;
            if (scope != 0) {
                v_add(&ctx, C30E_V_FK_RELATIONSHIP_EXPECTATION_MALFORMED,
                      C30E_V_SEV_ERROR, C30E_V_BASIS_ASSERTION,
                      SIZE_MAX, 0, 0, ep->task_id, ep->parent_task_id);
                continue;
            }
        } else {
            ctx.relationship_unqualified = 1;
        }
        int ir = v_edge_insert(expected_edge_table, edge_n, edge_mask,
                               ep->task_id, ep->parent_task_id, 0, i,
                               ep->evidence, ep->request_id, ep->forward_id);
        if (ir < 0) goto budget_fail;
        if (ir == 1)
            v_add(&ctx, C30E_V_FK_RELATIONSHIP_EXPECTATION_MALFORMED,
                  C30E_V_SEV_ERROR, C30E_V_BASIS_ASSERTION,
                  SIZE_MAX, 0, 0, ep->task_id, ep->parent_task_id);
    }

    for (size_t i = 0; i < parent_count; i++) {
        v_parent_observation *po = &parent_observations[i];
        v_task_node *child = &task_nodes[po->task_index];
        if (po->parent_task_id == 0 || child->parent_conflict ||
            !po->admitted)
            continue;
        size_t slot = 0;
        int fr = v_edge_find(expected_edge_table, edge_n, edge_mask,
                             child->task_id, po->parent_task_id, 0, &slot);
        if (fr < 0) goto budget_fail;
        int covered = p->parent_coverage == C30E_V_REL_COVERAGE_COMPLETE ||
                      p->parent_coverage == C30E_V_REL_COVERAGE_EMPTY;
        if (fr == 1) {
            if (covered &&
                po->evidence != C30E_V_EDGE_EVIDENCE_UNAVAILABLE)
                v_add(&ctx, C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED,
                      C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION,
                      po->source_index, 0, 0, child->task_id,
                      po->parent_task_id);
            continue;
        }
        v_edge_slot *expected_slot = &expected_edge_table[slot];
        if ((expected_slot->evidence_mask & (1u << po->evidence)) != 0 &&
            expected_slot->forward_id == po->forward_id &&
            memcmp(expected_slot->request_id, po->request_id,
                   C30E_CCTV_REQUEST_ID_BYTES) == 0)
            expected_slot->matched_evidence_mask |=
                (uint8_t)(1u << po->evidence);
    }
    for (size_t i = 0; i < edge_n; i++) {
        v_edge_slot *s = &expected_edge_table[i];
        if (!s->occupied) continue;
        if ((s->matched_evidence_mask & s->evidence_mask) !=
            s->evidence_mask) {
            v_add(&ctx, C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING,
                  C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION,
                  SIZE_MAX, 0, 0, s->predecessor, s->successor);
            ctx.relationship_unqualified = 1;
        }
    }

    /* Resolve dependency endpoints only after authoritative task definitions. */
    for (size_t i = 0; i < edge_count; i++) {
        v_dep_edge *e = &dep_edges[i];
        int covered = p->dependency_coverage == C30E_V_REL_COVERAGE_COMPLETE ||
                      p->dependency_coverage == C30E_V_REL_COVERAGE_EMPTY;
        if (e->predecessor_task_id == 0 || e->successor_task_id == 0) {
            v_add(&ctx, e->predecessor_task_id == 0 &&
                        e->successor_task_id == 0
                            ? C30E_V_FK_EDGE_ENDPOINT_AMBIGUOUS
                            : C30E_V_FK_EDGE_ENDPOINT_MISSING,
                  !(e->predecessor_task_id == 0 &&
                    e->successor_task_id == 0) &&
                          covered && task_coverage_usable &&
                          e->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                      ? C30E_V_SEV_ERROR : C30E_V_SEV_WARNING,
                  e->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                      ? C30E_V_BASIS_OBSERVED : C30E_V_BASIS_INFERENCE,
                  e->source_index, 0, 0, 0, 0);
            continue;
        }
        if (e->predecessor_task_id == e->successor_task_id) {
            v_add(&ctx, C30E_V_FK_EDGE_SELF_LINK,
                  e->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                      ? C30E_V_SEV_ERROR : C30E_V_SEV_WARNING,
                  e->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                      ? C30E_V_BASIS_OBSERVED : C30E_V_BASIS_INFERENCE,
                  e->source_index, 0, 0,
                  e->predecessor_task_id, 0);
            continue;
        }
        size_t pi = 0, si = 0;
        int pr = v_task_find(task_table, task_n, task_mask,
                             e->predecessor_task_id, &pi);
        int sr = v_task_find(task_table, task_n, task_mask,
                             e->successor_task_id, &si);
        if (pr < 0 || sr < 0) goto budget_fail;
        if (pr == 1 || sr == 1) {
            v_add(&ctx, C30E_V_FK_EDGE_ENDPOINT_MISSING,
                  covered && task_coverage_usable &&
                          e->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                      ? C30E_V_SEV_ERROR : C30E_V_SEV_WARNING,
                  e->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                      ? C30E_V_BASIS_OBSERVED : C30E_V_BASIS_INFERENCE,
                  e->source_index, 0, 0, 0,
                  pr == 1 ? e->predecessor_task_id : e->successor_task_id);
            continue;
        }
        v_task_node *pred = &task_nodes[pi], *succ = &task_nodes[si];
        if ((pred->existence_evidence_mask &
             (1u << C30E_V_EDGE_EVIDENCE_OBSERVED)) == 0 ||
            (succ->existence_evidence_mask &
             (1u << C30E_V_EDGE_EVIDENCE_OBSERVED)) == 0 ||
            pred->context_conflict || succ->context_conflict ||
            pred->context_uncertain || succ->context_uncertain) {
            v_add(&ctx, C30E_V_FK_EDGE_ENDPOINT_AMBIGUOUS,
                  C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE,
                  e->source_index, 0, 0, 0, 0);
            ctx.relationship_unqualified = 1;
            continue;
        }
        e->predecessor = pi;
        e->successor = si;
        int scope = v_scope_check(p->cross_scope_policy, pred, succ,
                                  context_table, context_n, context_mask,
                                  e->edge_request_id, e->edge_forward_id);
        if (scope < 0) goto budget_fail;
        if (scope != 0) {
            v_add(&ctx, C30E_V_FK_CROSS_SCOPE_FORBIDDEN,
                  scope == 1 &&
                          e->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                      ? C30E_V_SEV_ERROR : C30E_V_SEV_WARNING,
                  scope == 1 &&
                          e->evidence == C30E_V_EDGE_EVIDENCE_OBSERVED
                      ? C30E_V_BASIS_OBSERVED : C30E_V_BASIS_INFERENCE,
                  e->source_index, 0, 0, e->predecessor_task_id,
                  e->successor_task_id);
            ctx.relationship_unqualified = 1;
            continue;
        }
        int ir = v_edge_insert(edge_table, edge_n, edge_mask,
                               e->predecessor_task_id,
                               e->successor_task_id, e->edge_type,
                               e->source_index,
                               e->evidence, e->edge_request_id,
                               e->edge_forward_id);
        if (ir < 0) goto budget_fail;
        if (ir > 0)
            v_add(&ctx, C30E_V_FK_EDGE_REPEATED, C30E_V_SEV_INFO,
                  C30E_V_BASIS_OBSERVED, e->source_index,
                  0, 0, e->predecessor_task_id, e->successor_task_id);
        if (ir > 0) {
            size_t slot = 0;
            int fr = v_edge_find(edge_table, edge_n, edge_mask,
                                 e->predecessor_task_id,
                                 e->successor_task_id, e->edge_type, &slot);
            if (fr < 0) goto budget_fail;
            if (fr == 0 && edge_table[slot].context_conflict) {
                v_add(&ctx, C30E_V_FK_EDGE_EVIDENCE_CONFLICT,
                      C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE,
                      e->source_index, 0, 0, e->predecessor_task_id,
                      e->successor_task_id);
                ctx.relationship_unqualified = 1;
            }
        }
    }

    if (p->dependency_coverage == C30E_V_REL_COVERAGE_UNKNOWN ||
        p->dependency_coverage == C30E_V_REL_COVERAGE_PARTIAL) {
        v_add(&ctx, C30E_V_FK_DEPENDENCY_COVERAGE_MISSING,
              C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION,
              SIZE_MAX, 0, 0, 0, p->dependency_coverage);
        ctx.relationship_unqualified = 1;
    }

    /* Validate every supplied dependency expectation, even under PARTIAL or UNKNOWN coverage. */
    memset(expected_edge_table, 0, edge_n * sizeof(*expected_edge_table));
    for (size_t i = 0; i < in->expected_dependency_count; i++) {
        const c30e_v_expected_dependency *ed =
            &in->expected_dependencies[i];
        if (ed->predecessor_task_id == 0 || ed->successor_task_id == 0 ||
            ed->predecessor_task_id == ed->successor_task_id ||
            ed->edge_type < C30E_EDGE_DATA ||
            ed->edge_type > C30E_EDGE_POLICY ||
            ed->evidence > C30E_V_EDGE_EVIDENCE_UNAVAILABLE ||
            ed->scope_set != 1) {
            v_add(&ctx, C30E_V_FK_RELATIONSHIP_EXPECTATION_MALFORMED,
                  C30E_V_SEV_ERROR, C30E_V_BASIS_ASSERTION,
                  SIZE_MAX, 0, 0, ed->predecessor_task_id,
                  ed->successor_task_id);
            continue;
        }
        if (ed->evidence != C30E_V_EDGE_EVIDENCE_OBSERVED)
            ctx.relationship_unqualified = 1;
        size_t pred_index = 0, succ_index = 0;
        int pred_rc = v_task_find(task_table, task_n, task_mask,
                                  ed->predecessor_task_id, &pred_index);
        int succ_rc = v_task_find(task_table, task_n, task_mask,
                                  ed->successor_task_id, &succ_index);
        if (pred_rc < 0 || succ_rc < 0) goto budget_fail;
        if (pred_rc == 0 && succ_rc == 0 &&
            (task_nodes[pred_index].existence_evidence_mask &
             (1u << C30E_V_EDGE_EVIDENCE_OBSERVED)) != 0 &&
            (task_nodes[succ_index].existence_evidence_mask &
             (1u << C30E_V_EDGE_EVIDENCE_OBSERVED)) != 0 &&
            !task_nodes[pred_index].context_conflict &&
            !task_nodes[pred_index].context_uncertain &&
            !task_nodes[succ_index].context_conflict &&
            !task_nodes[succ_index].context_uncertain) {
            int scope = v_scope_check(
                p->cross_scope_policy, &task_nodes[pred_index],
                &task_nodes[succ_index], context_table, context_n,
                context_mask, ed->request_id, ed->forward_id);
            if (scope < 0) goto budget_fail;
            if (scope != 0) {
                v_add(&ctx, C30E_V_FK_RELATIONSHIP_EXPECTATION_MALFORMED,
                      C30E_V_SEV_ERROR, C30E_V_BASIS_ASSERTION,
                      SIZE_MAX, 0, 0, ed->predecessor_task_id,
                      ed->successor_task_id);
                continue;
            }
        } else {
            ctx.relationship_unqualified = 1;
        }
        int ir = v_edge_insert(expected_edge_table, edge_n, edge_mask,
                               ed->predecessor_task_id,
                               ed->successor_task_id, ed->edge_type, i,
                               ed->evidence, ed->request_id, ed->forward_id);
        if (ir < 0) goto budget_fail;
        if (ir == 1)
            v_add(&ctx, C30E_V_FK_RELATIONSHIP_EXPECTATION_MALFORMED,
                  C30E_V_SEV_ERROR, C30E_V_BASIS_ASSERTION,
                  SIZE_MAX, 0, 0, ed->predecessor_task_id,
                  ed->successor_task_id);
    }
    for (size_t i = 0; i < edge_n; i++) {
        v_edge_slot *actual = &edge_table[i];
        if (!actual->occupied || actual->edge_type == 0) continue;
        size_t slot = 0;
        int fr = v_edge_find(expected_edge_table, edge_n, edge_mask,
                             actual->predecessor, actual->successor,
                             actual->edge_type, &slot);
        if (fr < 0) goto budget_fail;
        if (fr == 1) {
            if (actual->evidence_mask !=
                    (uint8_t)(1u << C30E_V_EDGE_EVIDENCE_UNAVAILABLE) &&
                (p->dependency_coverage == C30E_V_REL_COVERAGE_COMPLETE ||
                p->dependency_coverage == C30E_V_REL_COVERAGE_EMPTY)
               )
                v_add(&ctx, C30E_V_FK_EXPECTED_RELATIONSHIP_UNEXPECTED,
                      C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION,
                      actual->edge_index,
                      0, 0, actual->predecessor, actual->successor);
            continue;
        }
        v_edge_slot *expected = &expected_edge_table[slot];
        if ((actual->evidence_mask & expected->evidence_mask) !=
            expected->evidence_mask) {
            ctx.relationship_unqualified = 1;
            continue;
        }
        if (!actual->context_conflict &&
            actual->forward_id == expected->forward_id &&
            memcmp(actual->request_id, expected->request_id,
                   C30E_CCTV_REQUEST_ID_BYTES) == 0)
            expected->matched_evidence_mask |= actual->evidence_mask;
    }
    for (size_t i = 0; i < edge_n; i++) {
        v_edge_slot *expected = &expected_edge_table[i];
        if (!expected->occupied) continue;
        if ((expected->matched_evidence_mask & expected->evidence_mask) !=
            expected->evidence_mask) {
            v_add(&ctx, C30E_V_FK_EXPECTED_RELATIONSHIP_MISSING,
                  C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION,
                  SIZE_MAX, 0, 0, expected->predecessor,
                  expected->successor);
            ctx.relationship_unqualified = 1;
        }
    }

    /* Build causal adjacency from observed and inferred evidence only. */
    size_t unique_edges = 0;
    for (size_t i = 0; i < node_count; i++) {
        task_nodes[i].first_out = SIZE_MAX;
        task_nodes[i].first_in = SIZE_MAX;
    }
    for (size_t i = 0; i < edge_n; i++) {
        v_edge_slot *slot = &edge_table[i];
        if (!slot->occupied || slot->edge_type == 0) continue;
        size_t pi = 0, si = 0;
        int pr = v_task_find(task_table, task_n, task_mask,
                             slot->predecessor, &pi);
        int sr = v_task_find(task_table, task_n, task_mask,
                             slot->successor, &si);
        if (pr < 0 || sr < 0) goto budget_fail;
        if (pr != 0 || sr != 0) goto budget_fail;
        if ((slot->evidence_mask &
             ((1u << C30E_V_EDGE_EVIDENCE_OBSERVED) |
              (1u << C30E_V_EDGE_EVIDENCE_INFERRED))) == 0)
            continue;
        if (unique_edges >= C30E_V_MAX_RELATIONSHIP_LINKS) goto limit;
        size_t ei = unique_edges++;
        dep_edges[ei].predecessor = pi;
        dep_edges[ei].successor = si;
        dep_edges[ei].edge_type = slot->edge_type;
        dep_edges[ei].evidence = slot->context_conflict
            ? (uint8_t)(slot->evidence_mask &
                        ~(1u << C30E_V_EDGE_EVIDENCE_OBSERVED))
            : slot->evidence_mask;
        dep_edges[ei].next_out = SIZE_MAX;
        dep_edges[ei].next_in = SIZE_MAX;
    }
    int any_cycle = v_dependency_cycle(
        task_nodes, node_count, dep_edges, unique_edges, edge_in, edge_queue,
        (uint8_t)((1u << C30E_V_EDGE_EVIDENCE_OBSERVED) |
                  (1u << C30E_V_EDGE_EVIDENCE_INFERRED)));
    if (any_cycle < 0) goto budget_fail;
    if (any_cycle) {
        int observed_cycle = v_dependency_cycle(
            task_nodes, node_count, dep_edges, unique_edges, edge_in, edge_queue,
            (uint8_t)(1u << C30E_V_EDGE_EVIDENCE_OBSERVED));
        if (observed_cycle < 0) goto budget_fail;
        v_add(&ctx, C30E_V_FK_EDGE_CYCLE,
              observed_cycle ? C30E_V_SEV_ERROR : C30E_V_SEV_WARNING,
              observed_cycle ? C30E_V_BASIS_OBSERVED :
                               C30E_V_BASIS_INFERENCE,
              SIZE_MAX, 0, 0, 0, 1);
        ctx.relationship_unqualified = 1;
    }

    if (p->parent_coverage == C30E_V_REL_COVERAGE_UNKNOWN ||
        p->parent_coverage == C30E_V_REL_COVERAGE_PARTIAL ||
        p->dependency_coverage == C30E_V_REL_COVERAGE_UNKNOWN ||
        p->dependency_coverage == C30E_V_REL_COVERAGE_PARTIAL ||
        !relationship_provenance)
        ctx.relationship_unqualified = 1;

    /* ---- E2.2d temporal correlation on the accepted-record boundary ------- */
    {
        int trc = v_temporal_pass(&ctx, in, p, prov, provenance_usable,
                                  record_valid, task_times,
                                  node_count, task_nodes, task_table, task_n,
                                  task_mask, gpu_table, gpu_n, gpu_mask);
        if (trc != 0) goto budget_fail;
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
        /* An occupied slot is not authoritative admission: a rejected or
         * ambiguous identity (record_valid == 0) cannot satisfy an
         * independent expectation merely because its key appears in the
         * index. */
        if (rc == 0 && record_valid[obs[slot].event_index]) {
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
            /* Only admitted identities count as observed evidence; rejected
             * records are admission failures, not expectation mismatches. */
            if (s->occupied && record_valid[s->event_index] && !s->expected_seen)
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
            /* The full-width snapshot epoch is an exact epoch value, not a
             * category breakdown or proof of complete loss accounting. It
             * must not be ignored when qualifying loss integrity. */
            if (s->drop_epoch != 0)
                v_add(&ctx, C30E_V_FK_DROP_EPOCH_EVIDENCE, C30E_V_SEV_WARNING,
                      C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0, s->drop_epoch);
        }

        /* Snapshot-kind distinctions: QUIESCENT permits nonzero
         * outstanding/pending; FINAL requires both to be zero because
         * shutdown freezes the recorder only once no reservation is open
         * and no pending slot remains. The later completeness decision
         * requires either snapshot kind to have no unsettled work. */
        if (provenance_usable && prov->snapshot_kind == C30E_V_SNAPSHOT_QUIESCENT) {
            uint64_t unsettled =
                (in->stats->outstanding != 0u ? 1u : 0u) |
                (in->stats->pending != 0u ? 2u : 0u);
            v_add(&ctx, C30E_V_FK_SNAPSHOT_QUIESCENT, C30E_V_SEV_INFO,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, unsettled);
        }
        if (snapshot_final && prov->snapshot_kind == C30E_V_SNAPSHOT_FINAL) {
            const c30e_cctv_stats *s = in->stats;
            uint8_t conflict = 0u;
            if (s->outstanding != 0u) conflict = (uint8_t)(conflict | 1u);
            if (s->pending != 0u) conflict = (uint8_t)(conflict | 2u);
            if (conflict != 0u)
                v_add(&ctx, C30E_V_FK_FINAL_SNAPSHOT_STATE_CONFLICT,
                      C30E_V_SEV_ERROR, C30E_V_BASIS_OBSERVED,
                      SIZE_MAX, 0, 0, 0, conflict);
        }
        if (snapshot_final) {
            snapshot_accounting_usable =
                prov->snapshot_kind == C30E_V_SNAPSHOT_QUIESCENT ||
                (prov->snapshot_kind == C30E_V_SNAPSHOT_FINAL &&
                 in->stats->outstanding == 0u && in->stats->pending == 0u);
        }

        /* Control-category counters are out of band: they never appear in
         * conservation equations E1-E4 or the drop-epoch equation E5. */
        {
            const c30e_cctv_stats *s = in->stats;
            uint32_t oob = 0u;
            if (s->dropped_allocation != 0u) oob = (uint32_t)(oob | 1u);
            if (s->owner_violations != 0u)   oob = (uint32_t)(oob | 2u);
            if (s->shutdown_refusals != 0u)  oob = (uint32_t)(oob | 4u);
            if (oob != 0u)
                v_add(&ctx, C30E_V_FK_COUNTER_CATEGORY_OUT_OF_BAND,
                      C30E_V_SEV_INFO, C30E_V_BASIS_OBSERVED,
                      SIZE_MAX, 0, 0, 0, oob);
            /* Registration admission failure is an E4 category, not event
             * loss: it is excluded from E1-E3 and from the drop-epoch sum. */
            if (s->dropped_admission != 0u)
                v_add(&ctx, C30E_V_FK_REGISTRATION_LOSS, C30E_V_SEV_INFO,
                      C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0,
                      s->dropped_admission);
            /* Abandoned reservations and explicitly discarded committed
             * events are separate loss categories and never double count. */
            uint32_t loss_cats = 0u;
            if (s->abandoned != 0u) loss_cats = (uint32_t)(loss_cats | 1u);
            if (s->lost != 0u)      loss_cats = (uint32_t)(loss_cats | 2u);
            if (loss_cats != 0u)
                v_add(&ctx, C30E_V_FK_LOSS_CATEGORY_DETAIL, C30E_V_SEV_INFO,
                      C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0, loss_cats);
        }
    }

    ctx.conservation_applicable =
        (p->accounting_policy != C30E_V_ACCOUNTING_NONE);
    ctx.conservation_qualified = 0;
    /* Conservation is mandatory. NONE skips its evaluation and therefore
     * cannot qualify the dimension or aggregate implemented-dimension result. */
    if (p->accounting_policy != C30E_V_ACCOUNTING_NONE) {
        int authority = stats_present && stats_run_ok &&
            snapshot_accounting_usable &&
            provenance_usable && prov->accounting_counters_trusted == 1 &&
            prov->accounting_scope_established == 1 &&
            prov->accounting_capture_coherent == 1 &&
            prov->accounting_no_counter_wrap == 1;
        v_account_pass(&ctx, in->stats, p, prov, authority);

        /* ---- E2.2e-M2 recorder-to-evidence reconciliation ---------------
         * Compare recorder-reported stats.collected with authoritative
         * admitted unique event identities. Gated on accounting authority
         * and footage-scope authority; scope is never inferred from counts
         * or snapshot kind. Rejected records and raw counts are diagnostic
         * facts, never compensation for missing identities. */
        {
            const c30e_cctv_stats *s = in->stats;
            uint64_t admitted_unique = 0, rejected_count = 0;
            for (size_t i = 0; i < obs_n; i++) {
                if (obs[i].occupied && record_valid[obs[i].event_index]) {
                    if (v_add_u64(admitted_unique, 1, &admitted_unique) != 0)
                        break;
                }
            }
            for (size_t i = 0; i < in->event_count; i++) {
                if (!record_valid[i]) {
                    if (v_add_u64(rejected_count, 1, &rejected_count) != 0)
                        break;
                }
            }
            v_reconciliation_pass(&ctx, s, p, prov,
                                  stats_present, provenance_usable, authority,
                                  admitted_unique, in->event_count, rejected_count);
        }
    }

    /* E2.2e-M3 conservation qualification. All applicable equations must be
     * balanced under accounting authority. E5 (drop-epoch consistency) is
     * applicable only when imposed by policy with proven scope; when it is
     * not imposed (NONE result) it does not block qualification. */
    if (ctx.conservation_applicable && ctx.conservation_evaluated) {
        const c30e_v_account_equation *a = report->accounting;
        int e5_ok = (a[4].result == C30E_V_ACCOUNT_RESULT_BALANCED) ||
                    (a[4].result == C30E_V_ACCOUNT_RESULT_NONE);
        ctx.conservation_qualified =
            a[0].result == C30E_V_ACCOUNT_RESULT_BALANCED &&
            a[1].result == C30E_V_ACCOUNT_RESULT_BALANCED &&
            a[2].result == C30E_V_ACCOUNT_RESULT_BALANCED &&
            a[3].result == C30E_V_ACCOUNT_RESULT_BALANCED && e5_ok;
    }

    report->dimensions_evaluated =
        C30E_V_IMPLEMENTED_DIMENSIONS & ~C30E_V_DIM_CONSERVATION;
    if (ctx.conservation_evaluated)
        report->dimensions_evaluated |= C30E_V_DIM_CONSERVATION;
    /* ---- E2.2e-M3 positive completeness gate ----------------------------
     * COMPLETE_FOR_PROFILE requires explicit positive evidence for every
     * mandatory obligation. Balanced arithmetic or matching counts alone are
     * never sufficient evidence of completeness, and no caller flag or empty
     * required-dimension mask can bypass the mandatory safeguards.
     * The gate is fail-closed: any unmet condition leaves completeness
     * unqualified. Because this single path runs on every return after all
     * findings are recorded, diagnostic truncation after an initially
     * positive predicate can never leave a stale verdict.
     */
    if (status == C30E_V_OK && !ctx.decisive && !ctx.incomplete &&
        !ctx.uncertain && !ctx.loss_unqualified && !report->findings_truncated &&
        no_wrap_evidence && order_guaranteed &&
        expectations_declared && expectations_independent &&
        p->expectations_complete && stats_present && snapshot_final &&
        stats_run_ok && provenance_usable &&
        /* Accounting authority: trusted counters, established scope, coherent
         * capture, and absence of recorder-side counter wrap. */
        prov->accounting_counters_trusted == 1 &&
        prov->accounting_scope_established == 1 &&
        prov->accounting_capture_coherent == 1 &&
        prov->accounting_no_counter_wrap == 1 &&
        /* Qualified conservation: all applicable conservation equations
         * balanced under accounting authority. */
        ctx.conservation_qualified &&
        /* Footage authority: the supplied footage must be complete cumulative
         * and its collection boundary provenance-qualified against the
         * accounting snapshot cutoff. A declared balanced subset is not
         * completeness evidence. */
        prov->footage_scope_qualified == 1 &&
        p->footage_scope == C30E_V_FOOTAGE_SCOPE_COMPLETE_CUMULATIVE &&
        /* Authoritative admitted-identity reconciliation must have run and
         * matched stats.collected. */
        ctx.reconciliation_done && ctx.reconciliation_match &&
        /* Qualified task and relationship coverage: PARTIAL/UNKNOWN coverage
         * or a failed relationship check blocks completeness. */
        !ctx.relationship_unqualified &&
        /* A quiescent cutoff is complete only after its reservations and
         * committed queue have settled; balance alone does not close work. */
        in->stats->outstanding == 0 && in->stats->pending == 0)
        ctx.completeness_candidate = 1;
    ctx.final_decision_pending = 1;

    report->api_status = status;
    v_finalize(&ctx);

    free(obs); free(exp); free(pstate); free(pairs); free(record_valid);
    free(context_table); free(parent_observations);
    free(task_table); free(task_nodes); free(edge_table);
    free(expected_edge_table); free(dep_edges);
    free(node_in); free(node_queue);
    free(edge_in); free(edge_queue);
    free(task_times); free(gpu_table);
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
    free(obs); free(exp); free(pstate); free(pairs); free(record_valid);
    free(context_table); free(parent_observations);
    free(task_table); free(task_nodes); free(edge_table);
    free(expected_edge_table); free(dep_edges);
    free(node_in); free(node_queue);
    free(edge_in); free(edge_queue);
    free(task_times); free(gpu_table);
    report->api_status = status = C30E_V_LIMIT;
    v_finalize(&ctx);
    return status;
}
