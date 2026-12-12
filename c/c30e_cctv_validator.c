/*
 * C30e E2.2b - independent OFFLINE trace validator (first increment).
 *
 * Standalone consumer of copied evidence only. No recorder calls, no live
 * inspection, no authentication, no production integration. See the header for
 * the scope and the explicitly unqualified dimensions.
 *
 * Build example (no production binaries touched):
 *   clang -std=c11 -Wall -Wextra -I../c -o test_c30e_cctv_validator \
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
        default: return "UNKNOWN";
    }
}

/* ---- Bounded hash tables (open addressing, linear probing) ----------------- */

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

/* Next power of two >= need, starting at 16, checked against overflow. */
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

/* Field-wise comparison of the semantic header; C padding is never compared. */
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

/* ---- Finding emission and classification ----------------------------------- */

typedef struct {
    c30e_v_report *rep;
    int decisive, incomplete, uncertain;
} v_ctx;

static void v_reset_report(c30e_v_report *r) {
    c30e_v_finding *findings = r->findings;
    size_t cap = r->findings_capacity;
    memset(r, 0, sizeof(*r));
    r->findings = findings;             /* caller-owned; never reallocated */
    r->findings_capacity = cap;
    r->classification = C30E_V_INDETERMINATE;
    r->analysis_eligibility = C30E_V_ELIG_UNKNOWN;
    /* completeness_established stays 0: it is only ever set from evidence. */
}

static void v_add(v_ctx *ctx, c30e_v_finding_kind kind, c30e_v_severity sev,
                  c30e_v_basis basis, size_t index, uint32_t pid, uint32_t seq,
                  uint64_t task_id, uint64_t detail) {
    c30e_v_report *r = ctx->rep;
    size_t cap = r->findings_capacity;

    if (sev == C30E_V_SEV_ERROR) ctx->decisive = 1;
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
        case C30E_V_FK_EXPECTED_CONFLICT:
        case C30E_V_FK_DUPLICATE_EXPECTATION:
        case C30E_V_FK_EXPECTED_PROVENANCE_WEAK:
        case C30E_V_FK_MISSING_COVERAGE:
        case C30E_V_FK_SNAPSHOT_MISSING:
        case C30E_V_FK_SNAPSHOT_PROVENANCE_MISSING:
        case C30E_V_FK_SNAPSHOT_KIND_UNSPECIFIED:
        case C30E_V_FK_SNAPSHOT_LIVE:
        case C30E_V_FK_DIMENSION_NOT_IMPLEMENTED:
        case C30E_V_FK_LIMIT_EXCEEDED:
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
    int have_prov = 0, order_guaranteed = 0, wrap_established = 0;
    int expectations_present = 0, expectations_independent = 0;
    int stats_present = 0, snapshot_final = 0;
    uint64_t decisive_snapshot_kind = 0;

    if (report == NULL) return C30E_V_BAD_ARGUMENT;
    v_reset_report(report);
    report->api_status = C30E_V_BAD_ARGUMENT;
    ctx.rep = report;
    ctx.decisive = ctx.incomplete = ctx.uncertain = 0;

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
         p->wrap_policy != C30E_V_WRAP_NONWRAPPING_SCOPE)) {
        v_add(&ctx, C30E_V_FK_UNSUPPORTED_PROFILE, C30E_V_SEV_ERROR,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, p->version);
        report->api_status = status = C30E_V_BAD_ARGUMENT;
        v_finalize(&ctx);
        return status;
    }

    prov = in->provenance;
    have_prov = (prov != NULL && prov->version == C30E_V_PROVENANCE_VERSION);
    if (prov == NULL || !have_prov) {
        v_add(&ctx, C30E_V_FK_SNAPSHOT_PROVENANCE_MISSING, C30E_V_SEV_WARNING,
              C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0,
              prov != NULL ? prov->version : 0);
    }
    if (have_prov) {
        order_guaranteed = prov->order_guaranteed != 0;
        expectations_independent = prov->expectations_independent != 0;
        if (memcmp(prov->run_id, p->run_id, sizeof(p->run_id)) != 0)
            v_add(&ctx, C30E_V_FK_RUN_MISMATCH, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
        decisive_snapshot_kind = prov->snapshot_kind;
    }
    if (!have_prov || !order_guaranteed)
        v_add(&ctx, C30E_V_FK_ORDER_INDETERMINATE, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);

    /* Manifest schema and run binding. */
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
    if ((uint64_t)in->event_count > in->manifest->buffer_capacity_events)
        v_add(&ctx, C30E_V_FK_CAPACITY_EXCEEDED, C30E_V_SEV_ERROR,
              C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0,
              in->manifest->buffer_capacity_events);

    /* Dimensions required by the profile that E2.2b does not implement. */
    {
        uint32_t missing = p->required_dimensions & ~C30E_V_IMPLEMENTED_DIMENSIONS;
        if (missing)
            v_add(&ctx, C30E_V_FK_DIMENSION_NOT_IMPLEMENTED, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, missing);
    }
    report->dimensions_evaluated = C30E_V_IMPLEMENTED_DIMENSIONS;
    report->analysis_eligibility = C30E_V_ELIG_UNKNOWN; /* deps/clocks unvalidated */
    report->independent_corroboration = 0;              /* offline: always absent */
    v_add(&ctx, C30E_V_FK_INDEPENDENT_CORROBORATION_ABSENT, C30E_V_SEV_INFO,
          C30E_V_BASIS_INFERENCE, SIZE_MAX, 0, 0, 0, 0);

    /* Allocate bounded work tables before any indexing. */
    if (v_pow2_at_least(in->event_count * 2, &obs_n) != 0 ||
        v_pow2_at_least(in->expected_count * 2, &exp_n) != 0 ||
        v_pow2_at_least(in->event_count * 2, &pstate_n) != 0)
        goto limit;
    /* checked aggregate scratch bound */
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

    /* ---- Pass 1: record validation, identity indexing, order checks -------- */
    for (size_t i = 0; i < in->event_count; i++) {
        const c30e_v_event_view *view = &in->events[i];
        c30e_cctv_event_header hdr;
        size_t pos, step;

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
        /* Never read beyond the independently supplied length. */
        memcpy(&hdr, view->bytes, sizeof(hdr));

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
        if (hdr.event_family == 0 || hdr.event_family > 32 ||
            (p->supported_family_mask &
             (1u << (hdr.event_family - 1))) == 0) {
            v_add(&ctx, C30E_V_FK_UNSUPPORTED_FAMILY, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                  hdr.producer_sequence, hdr.task_id, hdr.event_family);
            status = C30E_V_UNSUPPORTED;
            continue;
        }
        if (memcmp(hdr.run_id, p->run_id, sizeof(p->run_id)) != 0) {
            v_add(&ctx, C30E_V_FK_RUN_MISMATCH, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                  hdr.producer_sequence, hdr.task_id, 0);
            continue;
        }

        if (view->length > UINT64_MAX - bytes_total) {
            v_add(&ctx, C30E_V_FK_MALFORMED_INPUT, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                  hdr.producer_sequence, hdr.task_id, 0);
        } else {
            bytes_total += view->length;
        }

        /* Run-scoped identity index. The run_id is constant for this call,
         * validated above, so the key is (producer_id, sequence). */
        pos = v_hash_id(hdr.producer_id, hdr.producer_sequence, mask_obs);
        for (step = 0; step < obs_n; step++) {
            v_obs_slot *s = &obs[(pos + step) & mask_obs];
            if (!s->occupied) {
                s->occupied = 1;
                s->producer_id = hdr.producer_id;
                s->sequence = hdr.producer_sequence;
                s->event_index = i;
                s->expected_seen = 0;
                break;
            }
            if (s->producer_id == hdr.producer_id &&
                s->sequence == hdr.producer_sequence) {
                const c30e_cctv_event_header *first =
                    (const c30e_cctv_event_header *)in->events[s->event_index].bytes;
                v_add(&ctx, C30E_V_FK_DUPLICATE_KEY, C30E_V_SEV_ERROR,
                      C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                      hdr.producer_sequence, hdr.task_id, s->event_index);
                /* Field-wise compare: no C padding bytes are semantic. */
                if (first != NULL && in->events[s->event_index].length >= sizeof(hdr) &&
                    !v_hdr_equal(first, &hdr))
                    v_add(&ctx, C30E_V_FK_CONFLICTING_PAYLOAD, C30E_V_SEV_ERROR,
                          C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                          hdr.producer_sequence, hdr.task_id, s->event_index);
                break;
            }
        }

        /* Per-producer order, only in declared source order and only when the
         * caller declares that order preserves publication order. Array
         * position is NEVER used as a global execution ordering. */
        if (order_guaranteed) {
            pos = v_hash_pid(hdr.producer_id, mask_pstate);
            for (step = 0; step < pstate_n; step++) {
                v_prod_slot *s = &pstate[(pos + step) & mask_pstate];
                if (!s->occupied) {
                    s->occupied = 1;
                    s->producer_id = hdr.producer_id;
                    s->last_seq = hdr.producer_sequence;
                    break;
                }
                if (s->producer_id == hdr.producer_id) {
                    if (hdr.producer_sequence < s->last_seq) {
                        if (p->wrap_policy == C30E_V_WRAP_NONWRAPPING_SCOPE ||
                            (have_prov && prov->no_wrap_certified))
                            v_add(&ctx, C30E_V_FK_ORDER_VIOLATION,
                                  C30E_V_SEV_ERROR, C30E_V_BASIS_OBSERVED, i,
                                  hdr.producer_id, hdr.producer_sequence,
                                  hdr.task_id, s->last_seq);
                        else
                            v_add(&ctx, C30E_V_FK_AMBIGUOUS_WRAP,
                                  C30E_V_SEV_WARNING, C30E_V_BASIS_INFERENCE, i,
                                  hdr.producer_id, hdr.producer_sequence,
                                  hdr.task_id, s->last_seq);
                    }
                    s->last_seq = hdr.producer_sequence;
                    break;
                }
            }
        }

        if (hdr.drop_epoch == UINT8_MAX)
            v_add(&ctx, C30E_V_FK_DROP_EPOCH_UNCERTAIN, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_OBSERVED, i, hdr.producer_id,
                  hdr.producer_sequence, hdr.task_id, hdr.drop_epoch);

        if (npairs < in->event_count) {
            pairs[npairs].pid = hdr.producer_id;
            pairs[npairs].seq = hdr.producer_sequence;
            npairs++;
        }
    }

    if (bytes_total > in->manifest->buffer_capacity_bytes)
        v_add(&ctx, C30E_V_FK_CAPACITY_EXCEEDED, C30E_V_SEV_ERROR,
              C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0,
              in->manifest->buffer_capacity_bytes);

    /* ---- Sequence gaps: sorted per producer; cause remains unknown --------- */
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
    if (expectations_present && !expectations_independent)
        v_add(&ctx, C30E_V_FK_EXPECTED_PROVENANCE_WEAK, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);

    for (size_t j = 0; j < in->expected_count; j++) {
        const c30e_v_expected_event *e = &in->expected[j];
        size_t pos, step;

        pos = v_hash_id(e->producer_id, e->producer_sequence, mask_exp);
        for (step = 0; step < exp_n; step++) {
            v_exp_slot *s = &exp[(pos + step) & mask_exp];
            if (!s->occupied) {
                s->occupied = 1;
                s->producer_id = e->producer_id;
                s->sequence = e->producer_sequence;
                s->expected_index = j;
                break;
            }
            if (s->producer_id == e->producer_id &&
                s->sequence == e->producer_sequence) {
                v_add(&ctx, C30E_V_FK_DUPLICATE_EXPECTATION, C30E_V_SEV_WARNING,
                      C30E_V_BASIS_ASSERTION, SIZE_MAX, e->producer_id,
                      e->producer_sequence, e->task_id, s->expected_index);
                break;
            }
        }

        pos = v_hash_id(e->producer_id, e->producer_sequence, mask_obs);
        {
            int found = 0;
            for (step = 0; step < obs_n; step++) {
                v_obs_slot *s = &obs[(pos + step) & mask_obs];
                if (!s->occupied) break; /* probe ends: identity is absent */
                if (s->producer_id == e->producer_id &&
                    s->sequence == e->producer_sequence) {
                    const c30e_v_event_view *view = &in->events[s->event_index];
                    s->expected_seen = 1;
                    found = 1;
                    if (e->check_task_id &&
                        view->length >= sizeof(c30e_cctv_event_header)) {
                        c30e_cctv_event_header eh;
                        memcpy(&eh, view->bytes, sizeof(eh));
                        if (eh.task_id != e->task_id)
                            v_add(&ctx, C30E_V_FK_EXPECTED_CONFLICT,
                                  C30E_V_SEV_WARNING, C30E_V_BASIS_ASSERTION,
                                  s->event_index, e->producer_id,
                                  e->producer_sequence, e->task_id, eh.task_id);
                    }
                    break;
                }
            }
            if (!found)
                v_add(&ctx, C30E_V_FK_EXPECTED_MISSING, C30E_V_SEV_WARNING,
                      C30E_V_BASIS_ASSERTION, SIZE_MAX, e->producer_id,
                      e->producer_sequence, e->task_id, 0);
        }
    }

    /* Unexpected observed identities only against a complete, independent set. */
    if (expectations_present && p->expectations_complete &&
        expectations_independent) {
        for (size_t i = 0; i < obs_n; i++) {
            v_obs_slot *s = &obs[i];
            if (s->occupied && !s->expected_seen)
                v_add(&ctx, C30E_V_FK_EXPECTED_UNEXPECTED, C30E_V_SEV_WARNING,
                      C30E_V_BASIS_ASSERTION, s->event_index, s->producer_id,
                      s->sequence, 0, 0);
        }
    }
    if (p->require_expectations && !expectations_present)
        v_add(&ctx, C30E_V_FK_MISSING_COVERAGE, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);

    /* ---- Accounting snapshot: availability, provenance, run binding ------- */
    stats_present = in->stats != NULL;
    if (!stats_present) {
        v_add(&ctx, C30E_V_FK_SNAPSHOT_MISSING, C30E_V_SEV_WARNING,
              C30E_V_BASIS_OBSERVED, SIZE_MAX, 0, 0, 0, 0);
    } else {
        if (in->stats_run_id == NULL ||
            memcmp(in->stats_run_id, p->run_id, C30E_CCTV_RUN_ID_BYTES) != 0)
            v_add(&ctx, C30E_V_FK_SNAPSHOT_RUN_MISMATCH, C30E_V_SEV_ERROR,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
        if (!have_prov || decisive_snapshot_kind == C30E_V_SNAPSHOT_NONE)
            v_add(&ctx, C30E_V_FK_SNAPSHOT_KIND_UNSPECIFIED, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0,
                  decisive_snapshot_kind);
        if (decisive_snapshot_kind == C30E_V_SNAPSHOT_FINAL ||
            decisive_snapshot_kind == C30E_V_SNAPSHOT_QUIESCENT)
            snapshot_final = 1;
        if (decisive_snapshot_kind == C30E_V_SNAPSHOT_LIVE)
            v_add(&ctx, C30E_V_FK_SNAPSHOT_LIVE, C30E_V_SEV_WARNING,
                  C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
        /* Declared loss is reported, never converted into a gap-to-drop map. */
        {
            const c30e_cctv_stats *s = in->stats;
            uint64_t loss = s->dropped_capacity + s->dropped_retired +
                            s->dropped_shutdown + s->dropped_conflict +
                            s->dropped_invalid + s->abandoned + s->lost +
                            s->dropped_admission;
            if (loss != 0 || s->drop_epoch != 0)
                v_add(&ctx, C30E_V_FK_DECLARED_LOSS, C30E_V_SEV_WARNING,
                      C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, loss);
        }
    }
    if (p->require_snapshot && !snapshot_final)
        v_add(&ctx, C30E_V_FK_SNAPSHOT_MISSING, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);

    /* ---- Wrap establishment ------------------------------------------------ */
    wrap_established = (p->wrap_policy == C30E_V_WRAP_NONWRAPPING_SCOPE) ||
                       (have_prov && prov->no_wrap_certified);
    if (!wrap_established)
        v_add(&ctx, C30E_V_FK_WRAP_UNESTABLISHED, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, 0);
    if (stats_present && p->wrap_policy == C30E_V_WRAP_NONWRAPPING_SCOPE &&
        in->stats->accepted > (uint64_t)UINT32_MAX + 1u) {
        wrap_established = 0;
        v_add(&ctx, C30E_V_FK_WRAP_UNESTABLISHED, C30E_V_SEV_WARNING,
              C30E_V_BASIS_ASSERTION, SIZE_MAX, 0, 0, 0, in->stats->accepted);
    }

    /* ---- Positive completeness, established only from the evidence above --- */
    if (status == C30E_V_OK && !ctx.decisive && !ctx.incomplete &&
        !ctx.uncertain && !report->findings_truncated &&
        wrap_established && order_guaranteed &&
        (p->required_dimensions & ~C30E_V_IMPLEMENTED_DIMENSIONS) == 0 &&
        (!p->require_expectations ||
         (expectations_present && expectations_independent &&
          p->expectations_complete)) &&
        (!p->require_snapshot || snapshot_final))
        report->completeness_established = 1;

    report->api_status = status;
    v_finalize(&ctx);

    free(obs);
    free(exp);
    free(pstate);
    free(pairs);
    return status;

limit:
    v_add(&ctx, C30E_V_FK_LIMIT_EXCEEDED, C30E_V_SEV_WARNING,
          C30E_V_BASIS_INFERENCE, SIZE_MAX, 0, 0, 0, scratch);
    free(obs);
    free(exp);
    free(pstate);
    free(pairs);
    report->api_status = status = C30E_V_LIMIT;
    v_finalize(&ctx);
    return status;
}
