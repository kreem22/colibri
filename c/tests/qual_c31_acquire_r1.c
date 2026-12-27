#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <math.h>
#include <omp.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define QWEN36_NO_MAIN
#define COLI_C31_QUAL_TEST
#include "../qwen36.c"

#include <CommonCrypto/CommonDigest.h>

#include "c31_fixture_file.h"

#define EXPERTS 32
#define TOPK 8
#define ROWS 12
#define HIDDEN 256
#define INTER 256
#define MAX_CAP 10

/* ---- COLI_C31_QUAL_TEST hook symbols (same contract as qual_c31.c) ---- */
int c31_qual_pthread_create_fail;
int c31_qual_join_failure_after_real_join;
int c31_qual_fail_body_eid = -1;
int c31_qual_force_act_failure_eid = -1;
int c31_qual_fail_size_once;
int c31_qual_pair_completed;
int c31_qual_force_observer_incomplete;
int c31_qual_reset_observer_switch;
int c31_qual_canonical_order[256];
int c31_qual_canonical_count;
int c31_qual_adjacent_canonical_order[256];
int c31_qual_adjacent_canonical_count;
int c31_qual_pthread_create(pthread_t *t, const pthread_attr_t *a,
                            void *(*s)(void *), void *arg) {
    if (c31_qual_pthread_create_fail) return EAGAIN;
    return pthread_create(t, a, s, arg);
}
int c31_qual_pthread_join(pthread_t t, void **r) {
    int rc = pthread_join(t, r);
    if (!rc && c31_qual_join_failure_after_real_join) return EIO;
    return rc;
}

static int failures;
static Model M;
static Slot slots[MAX_CAP];
static Q36PrefillTiming timing;
static int64_t gqe_total;
static int no_busy_slots(void) {
    for (int i = 0; i < M.cache[0].n; i++)
        if (__atomic_load_n(&M.cache[0].slots[i].busy, __ATOMIC_ACQUIRE) != 0)
            return 0;
    return 1;
}

static void check(int ok, const char *name) {
    printf("{\"kind\":\"check\",\"name\":\"%s\",\"pass\":%s}\n", name, ok ? "true" : "false");
    fflush(stdout);
    if (!ok) failures++;
}
static uint32_t rng_next(uint32_t *s) {
    *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5;
    return *s;
}
static void fill_codes(uint8_t *p, size_t n, uint32_t *seed) {
    for (size_t i = 0; i < n; i++) p[i] = (uint8_t)rng_next(seed);
}
static void sane_scales(uint8_t *w, int rows, int64_t row_bytes, int block_bytes) {
    for (int r = 0; r < rows; r++)
        for (int64_t b = 0; b < row_bytes; b += block_bytes) {
            w[(size_t)r * row_bytes + b] = 0;
            w[(size_t)r * row_bytes + b + 1] = 0x20;
        }
}
/* Deterministic per-expert slab bytes (gate|up|down), identical to the
 * qual_c31 fixture convention. */
static void fill_expert_slab(int eid, uint8_t *buf, int64_t eb_g, int64_t eb_u, int64_t eb_d,
                             int64_t rb_g, int64_t rb_d) {
    uint32_t seed = (uint32_t)(0x9e3779b9u ^ (unsigned)eid * 7919u);
    fill_codes(buf, (size_t)eb_g, &seed);
    sane_scales(buf, INTER, rb_g, GQ_TYPES[GQ_IQ2_XXS].bytes);
    fill_codes(buf + eb_g, (size_t)eb_u, &seed);
    sane_scales(buf + eb_g, INTER, rb_g, GQ_TYPES[GQ_IQ2_XXS].bytes);
    fill_codes(buf + eb_g + eb_u, (size_t)eb_d, &seed);
    sane_scales(buf + eb_g + eb_u, HIDDEN, rb_d, GQ_TYPES[GQ_IQ3_XXS].bytes);
}

/* ---------------- synthetic GGUF container writer ---------------- */
static void ggu32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void ggu64(FILE *f, uint64_t v) { fwrite(&v, 8, 1, f); }
static void ggstr(FILE *f, const char *s) { uint64_t n = strlen(s); ggu64(f, n); fwrite(s, 1, n, f); }
static void gg_kv_string(FILE *f, const char *key, const char *val) {
    ggstr(f, key); ggu32(f, GGUF_T_STRING); ggstr(f, val);
}
static void gg_kv_u32_array(FILE *f, const char *key, const uint32_t *vals, uint64_t n) {
    ggstr(f, key); ggu32(f, GGUF_T_ARRAY); ggu32(f, GGUF_T_U32); ggu64(f, n);
    for (uint64_t i = 0; i < n; i++) ggu32(f, vals[i]);
}
static void gg_kv_u64_array(FILE *f, const char *key, const uint64_t *vals, uint64_t n) {
    ggstr(f, key); ggu32(f, GGUF_T_ARRAY); ggu32(f, GGUF_T_U64); ggu64(f, n);
    for (uint64_t i = 0; i < n; i++) ggu64(f, vals[i]);
}
/* Write a bounded expert-packed-v1 container: one layer, `n_experts`
 * experts, gate/up IQ2_XXS (HIDDEN cols), down IQ3_XXS (INTER cols).
 * Returns 0 on success, -1 on error. */
static int write_synthetic_container(const char *path, int n_experts, int hidden, int inter) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    int64_t rb_g = gq_row_bytes(GQ_IQ2_XXS, hidden);   /* bytes per gate/up row */
    int64_t rb_d = gq_row_bytes(GQ_IQ3_XXS, inter);    /* bytes per down row */
    if (rb_g < 0 || rb_d < 0) { fclose(f); return -1; }
    int64_t eb_g = (int64_t)inter * rb_g;
    int64_t eb_u = (int64_t)inter * rb_g;
    int64_t eb_d = (int64_t)hidden * rb_d;
    int64_t stride = eb_g + eb_u + eb_d;
    /* header */
    fwrite("GGUF", 1, 4, f);
    ggu32(f, 3);                    /* version */
    ggu64(f, 1);                    /* n_tensors */
    ggu64(f, 4);                    /* n_kv */
    gg_kv_string(f, "colibri.layout", "expert-packed-v1");
    uint32_t types[3] = { GQ_IQ2_XXS, GQ_IQ2_XXS, GQ_IQ3_XXS };
    gg_kv_u32_array(f, "colibri.expert_types", types, 3);
    uint64_t bytes[3] = { (uint64_t)eb_g, (uint64_t)eb_u, (uint64_t)eb_d };
    gg_kv_u64_array(f, "colibri.expert_bytes", bytes, 3);
    uint64_t strides[1] = { (uint64_t)stride };
    gg_kv_u64_array(f, "colibri.expert_stride", strides, 1);
    /* tensor entry */
    ggstr(f, "blk.0.ffn_exps_colibri");
    ggu32(f, 2);                    /* n_dims */
    ggu64(f, (uint64_t)stride);     /* ne[0] = stride */
    ggu64(f, (uint64_t)n_experts);  /* ne[1] = n_experts */
    ggu32(f, GQ_I8);                /* type (only used for nbytes math) */
    ggu64(f, 0);                    /* relative offset */
    /* pad to 32-byte alignment */
    long pos = ftell(f);
    long pad = (32 - (pos % 32)) % 32;
    for (long i = 0; i < pad; i++) fputc(0, f);
    /* data: per-expert slabs */
    uint8_t *slab = malloc((size_t)stride);
    if (!slab) { fclose(f); return -1; }
    for (int e = 0; e < n_experts; e++) {
        fill_expert_slab(e, slab, eb_g, eb_u, eb_d, rb_g, rb_d);
        fwrite(slab, 1, (size_t)stride, f);
    }
    free(slab);
    return fixture_writer_close(f);
}

/* ---------------- file-backed model setup ---------------- */
static int setup_gguf(int cap, const int *resident_eids, int n_res) {
    if (!g_container_path[0] && fixture_container_init()) {
        fprintf(stderr, "failed to create synthetic container location\n");
        return -1;
    }
    fixture_setup_control();
    if (gguf_open(&g_gg, g_container_path)) {
        fprintf(stderr, "gguf_open: %s\nfixture_setup_failed_before_model_cache\n", g_gg.err);
        exit(2); /* Fatal fixture input error: no computation may follow. */
    }
    g_gguf = 1;
    memset(&M, 0, sizeof M);
    memset(slots, 0, sizeof slots);
    M.c.n_layers = 1; M.c.n_experts = EXPERTS; M.c.topk = TOPK;
    M.c.inter = INTER; M.c.hidden = HIDDEN; M.c.ehid = HIDDEN;
    M.c.post_eps = 1e-6f;
    M.is_queued = calloc((size_t)EXPERTS, 1);
    M.is_pinned = calloc((size_t)EXPERTS, 1);
    M.cache = calloc(1, sizeof *M.cache);
    if (!M.is_queued || !M.is_pinned || !M.cache) {
        fprintf(stderr, "fixture setup allocation failed\n"); exit(2);
    }
    M.cache[0].slots = slots;
    M.cache[0].cap = cap;
    M.cache[0].n = 0;
    M.cache[0].slot_by_expert = malloc((size_t)EXPERTS * sizeof(int));
    if (!M.cache[0].slot_by_expert) {
        fprintf(stderr, "fixture setup index allocation failed\n"); exit(2);
    }
    for (int i = 0; i < EXPERTS; i++) M.cache[0].slot_by_expert[i] = -1;
    M.L = calloc(1, sizeof *M.L);
    if (!M.L) { fprintf(stderr, "fixture setup layer allocation failed\n"); exit(2); }
    M.clock = 1000;
    g_q36_prefill_timing = &timing;
    memset(&timing, 0, sizeof timing);
    gguf_map_experts(&M);
    gqe_total = M.gqx[0].hb_g + M.gqx[0].hb_u + M.gqx[0].hb_d;
    /* Publish resident experts through the REAL load path. */
    for (int i = 0; i < n_res; i++) {
        int e = resident_eids[i];
        Slot *s = &slots[i];
        slot_ensure_allocated(&M, 0, s);
        load_expert_merged(&M, 0, e, s);
        pthread_mutex_lock(&g_pilot_mx);
        cache_publish(&M, 0, s, e);
        s->used = ++M.clock;
        M.cache[0].n = i + 1;
        pthread_mutex_unlock(&g_pilot_mx);
    }
    return 0;
}
static void teardown_gguf(void) {
    for (int i = 0; i < MAX_CAP; i++) {
        if (slots[i].gqe) { free(slots[i].gqe); slots[i].gqe = NULL; }
        slots[i].zcg = slots[i].zcu = slots[i].zcd = NULL;
        slots[i].eid = -1; slots[i].busy = 0; slots[i].used = 0; slots[i].pinned = 0;
    }
    if (M.gqx) { free(M.gqx); M.gqx = NULL; }
    free(M.L); M.L = NULL;
    free(M.cache[0].slot_by_expert);
    free(M.cache); M.cache = NULL;
    free(M.is_queued); M.is_queued = NULL;
    free(M.is_pinned); M.is_pinned = NULL;
    if (g_gguf) { gguf_close(&g_gg); g_gguf = 0; }
    g_q36_prefill_timing = NULL;
}
/* Expected slab bytes for an expert, regenerated by the same generator. */
static void expected_slab(int eid, uint8_t *buf) {
    int64_t rb_g = gq_row_bytes(GQ_IQ2_XXS, HIDDEN);
    int64_t rb_d = gq_row_bytes(GQ_IQ3_XXS, INTER);
    int64_t eb_g = (int64_t)INTER * rb_g, eb_u = (int64_t)INTER * rb_g, eb_d = (int64_t)HIDDEN * rb_d;
    fill_expert_slab(eid, buf, eb_g, eb_u, eb_d, rb_g, rb_d);
}
static int slot_bytes_match(const Slot *s, int eid) {
    uint8_t *exp = malloc((size_t)gqe_total);
    expected_slab(eid, exp);
    int ok = 0;
    if (s->gqe) {
        ok = memcmp(s->gqe, exp, (size_t)gqe_total) == 0;
    } else if (s->zcg && s->zcu && s->zcd) {
        int64_t eb_g = M.gqx[0].hb_g, eb_u = M.gqx[0].hb_u, eb_d = M.gqx[0].hb_d;
        ok = memcmp(s->zcg, exp, (size_t)eb_g) == 0 &&
             memcmp(s->zcu, exp + eb_g, (size_t)eb_u) == 0 &&
             memcmp(s->zcd, exp + eb_g + eb_u, (size_t)eb_d) == 0;
    }
    free(exp);
    return ok;
}
/* ================= C31-03C-R1: Acquisition Integrity and Qualification ======
 * Independent controls for F01-F07 against the integrated acquisition path.
 * All scenarios use the production translation unit (../qwen36.c) and the
 * real cache implementation. No model launches, no Metal dispatches.
 * ========================================================================= */
int c31_qual_slot_alloc_fail;
int c31_qual_scratch_alloc_fail;
int c31_qual_slot_alloc_attempts;
int c31_qual_slot_alloc_successes;
int c31_qual_scratch_alloc_attempts;
int c31_qual_scratch_alloc_successes;
int c31_qual_slot_alloc_frees;
int c31_qual_scratch_alloc_frees;
int c31_qual_pair_order[256];
int c31_qual_pair_order_count;
static void install_hooks(void (*after_res)(void), void (*before_disp)(void)) {
    c31_qual_set_hooks(after_res, before_disp);
}

static int skipped;
static void skip(const char *name, const char *why) {
    printf("{\"kind\":\"skip\",\"name\":\"%s\",\"why\":\"%s\"}\n", name, why);
    fflush(stdout);
    skipped++;
}
static void diag_reset(void) {
    memset(&c31_diag, 0, sizeof c31_diag);
    c31_qual_pair_completed = 0;
    c31_qual_pair_order_count = 0;
    c31_qual_canonical_count = 0;
    c31_qual_adjacent_canonical_count = 0;
    install_hooks(NULL, NULL);
    c31_qual_slot_alloc_fail = 0;
    c31_qual_scratch_alloc_fail = 0;
    c31_qual_slot_alloc_attempts = 0;
    c31_qual_slot_alloc_successes = 0;
    c31_qual_scratch_alloc_attempts = 0;
    c31_qual_scratch_alloc_successes = 0;
    c31_qual_slot_alloc_frees = 0;
    c31_qual_scratch_alloc_frees = 0;
    c31_qual_after_slot_alloc_rollback_cb = NULL;
    c31_qual_pthread_create_fail = 0;
    c31_qual_fail_body_eid = -1;
}
static int cache_index_consistent(int expect_all_busy_zero) {
    LCache *lc = &M.cache[0];
    if (lc->n < 0 || lc->n > lc->cap) return 0;
    for (int i = 0; i < lc->n; i++) {
        Slot *s = &lc->slots[i];
        if (expect_all_busy_zero && s->busy != 0) return 0;
        if (s->eid < 0 || s->eid >= EXPERTS) return 0;
        if (lc->slot_by_expert[s->eid] != i) return 0;
    }
    for (int e = 0; e < EXPERTS; e++) {
        int idx = lc->slot_by_expert[e], count = 0;
        for (int i = 0; i < lc->n; i++) if (lc->slots[i].eid == e) count++;
        if (count > 1) return 0;                 /* duplicate publication */
        if (idx >= 0 && (idx >= lc->n || lc->slots[idx].eid != e)) return 0;
        if (idx < 0 && count != 0) return 0;     /* index loss */
    }
    return 1;
}
static int slot_storage_empty(const Slot *s) {
    return !s->g && !s->u && !s->d && !s->pw && !s->gqe &&
           !s->gs && !s->us && !s->ds && !s->g4 && !s->u4 && !s->d4 &&
           !s->t8 && !s->t8s && !s->zcg && !s->zcu && !s->zcd &&
           s->busy == 0;
}
static void make_pair_routing(int idx[24], float val[24], int *cnt, int *tok, float *wt) {
    memset(idx, -1, sizeof(int) * 24);
    for (int r = 0; r < 12; r++) {
        idx[r * 2 + 0] = 3; val[r * 2 + 0] = 0.3f + 0.01f * r;
        idx[r * 2 + 1] = 7; val[r * 2 + 1] = 0.5f + 0.01f * r;
    }
    memset(cnt, 0, sizeof(int) * (EXPERTS + 1));
    for (int r = 0; r < 24; r++) if (idx[r] >= 0) cnt[idx[r] + 1]++;
    for (int e = 0; e < EXPERTS; e++) cnt[e + 1] += cnt[e];
    int *fill = malloc(sizeof(int) * EXPERTS);
    memcpy(fill, cnt, sizeof(int) * EXPERTS);
    for (int r = 0; r < 24; r++) if (idx[r] >= 0) {
        int p = fill[idx[r]]++; tok[p] = r / 2; wt[p] = val[r];
    }
    free(fill);
}
static float *make_x(void) {
    float *x = malloc((size_t)12 * HIDDEN * sizeof(float));
    uint32_t seed = 424242;
    for (int i = 0; i < 12 * HIDDEN; i++)
        x[i] = (float)(rng_next(&seed) % 2001) * 0.0005f - 0.5f;
    return x;
}

/* ---------------- F01: per-expert ownership and hold leak ---------------- */
typedef struct {
    int a_res, b_res;
    int cap;
} Residency;
static const Residency residency_cases[4] = {
    {1, 1, 4},   /* both resident */
    {1, 0, 4},   /* A resident, B absent */
    {0, 1, 4},   /* A absent, B resident */
    {0, 0, 4}    /* both absent */
};
/* Detector for F01's exact symptom: held slots after a refusal/failure.
 * Returns 1 when a leak is present. */
static int detect_leaked_holds(int e1, int e2) {
    int a = -1, b = -1;
    pthread_mutex_lock(&g_pilot_mx);
    Slot *s1 = slot_indexed(&M, 0, e1), *s2 = slot_indexed(&M, 0, e2);
    if (s1) a = (int)__atomic_load_n(&s1->busy, __ATOMIC_ACQUIRE);
    if (s2) b = (int)__atomic_load_n(&s2->busy, __ATOMIC_ACQUIRE);
    int any = 0;
    for (int i = 0; i < M.cache[0].n; i++)
        if (__atomic_load_n(&M.cache[0].slots[i].busy, __ATOMIC_ACQUIRE) != 0) any = 1;
    pthread_mutex_unlock(&g_pilot_mx);
    (void)a; (void)b;
    return any;
}
static void test_f01_ownership_matrix(void) {
    int idx[24]; float val[24], wt[24]; int cnt[EXPERTS + 1], tok[24];
    make_pair_routing(idx, val, cnt, tok, wt);
    float *x = make_x();
    float *out = calloc((size_t)12 * HIDDEN, sizeof(float));
    const int n1 = cnt[4] - cnt[3], n2 = cnt[8] - cnt[7];
    for (int c = 0; c < 4; c++) {
        char name[96];
        int res_ids[2], nres = 0;
        if (residency_cases[c].a_res) res_ids[nres++] = 3;
        if (residency_cases[c].b_res) res_ids[nres++] = 7;
        /* Failure 0: baseline success */
        snprintf(name, sizeof name, "f01_r%d_success_clean_holds", c);
        diag_reset(); if (setup_gguf(residency_cases[c].cap, nres ? res_ids : NULL, nres)) { check(0, "setup_gguf_failed"); return; }
        memset(out, 0, (size_t)12 * HIDDEN * sizeof(float));
        int e1 = -1, e2 = -1;
        C31Result res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
        check(res == C31_COMPLETED && e1 == 3 && e2 == 7 &&
              !detect_leaked_holds(3, 7) && cache_index_consistent(1) &&
              c31_diag.prep_owned_releases == 2, name);
        teardown_gguf();
        /* Failure 1: deterministic bounded scratch allocation failure */
        snprintf(name, sizeof name, "f01_r%d_scratch_alloc_fail_releases", c);
        diag_reset(); if (setup_gguf(residency_cases[c].cap, nres ? res_ids : NULL, nres)) { check(0, "setup_gguf_failed"); return; }
        c31_qual_scratch_alloc_fail = 1;
        res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
        c31_qual_scratch_alloc_fail = 0;
        check(res == C31_REFUSED && c31_diag.refusal[C31_REF_SCRATCH_OOM] == 1 &&
              !detect_leaked_holds(3, 7) && cache_index_consistent(1) &&
              c31_diag.prep_owned_releases == 2 && c31_diag.prep_refusals == 1 &&
              c31_diag.completed_pairs == 0, name);
        teardown_gguf();
        /* Failure 2: helper creation failure (the exact baseline F01 defect) */
        snprintf(name, sizeof name, "f01_r%d_helper_create_fail_releases", c);
        diag_reset(); if (setup_gguf(residency_cases[c].cap, nres ? res_ids : NULL, nres)) { check(0, "setup_gguf_failed"); return; }
        c31_qual_pthread_create_fail = 1;
        res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
        c31_qual_pthread_create_fail = 0;
        check(res == C31_REFUSED && c31_diag.refusal[C31_REF_HELPER_CREATE] == 1 &&
              !detect_leaked_holds(3, 7) && cache_index_consistent(1) &&
              c31_diag.prep_owned_releases == 2 &&
              c31_diag.prep_hits == residency_cases[c].a_res + residency_cases[c].b_res &&
              c31_diag.prep_misses == !residency_cases[c].a_res + !residency_cases[c].b_res &&
              c31_diag.prep_loads == c31_diag.prep_misses, name);
        teardown_gguf();
        /* Failure 3: fail the second real slot allocation, not the first. */
        if (residency_cases[c].a_res + residency_cases[c].b_res == 0) {
            if (g_zc == 0) {
                snprintf(name, sizeof name, "f01_r%d_second_slot_allocation_rollback", c);
                diag_reset(); if (setup_gguf(residency_cases[c].cap, nres ? res_ids : NULL, nres)) { check(0, "setup_gguf_failed"); return; }
                c31_qual_slot_alloc_fail = 2;
                res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
                c31_qual_slot_alloc_fail = 0;
                check(res == C31_REFUSED && c31_diag.refusal[C31_REF_SLOT_ALLOC] == 1 &&
                      M.cache[0].n == 0 && !detect_leaked_holds(3, 7) &&
                      cache_index_consistent(1) &&
                      c31_qual_slot_alloc_attempts == 2 &&
                      c31_qual_slot_alloc_successes == 1 &&
                      c31_diag.prep_rollbacks == 2 &&
                      slot_storage_empty(&slots[0]) && slot_storage_empty(&slots[1]) &&
                      c31_diag.prep_owned_releases == 0, name);
                teardown_gguf();
            } else {
                skip("f01_second_slot_allocation_rollback",
                     "zero-copy mmap path performs no per-slot weight allocation");
            }
        } else if (nres == 1) {
            if (g_zc == 0) {
                snprintf(name, sizeof name, "f01_r%d_reservation_rollback_after_hold", c);
                diag_reset(); if (setup_gguf(residency_cases[c].cap, nres ? res_ids : NULL, nres)) { check(0, "setup_gguf_failed"); return; }
                c31_qual_slot_alloc_fail = 1;
                res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
                c31_qual_slot_alloc_fail = 0;
                int expected_releases = residency_cases[c].a_res ? 1 : 0;
                check(res == C31_REFUSED && c31_diag.refusal[C31_REF_SLOT_ALLOC] == 1 &&
                      !detect_leaked_holds(3, 7) && cache_index_consistent(1) &&
                      c31_qual_slot_alloc_attempts == 1 &&
                      c31_qual_slot_alloc_successes == 0 &&
                      c31_diag.prep_owned_releases == expected_releases &&
                      c31_diag.prep_rollbacks == 1, name);
                teardown_gguf();
            } else {
                skip("f01_slot_allocation_rollback_after_hold",
                     "zero-copy mmap path performs no per-slot weight allocation");
            }
        } else {
            skip("f01_r0_reservation_rollback",
                 "both experts resident: no slot reservation to roll back");
        }
    }
    free(x); free(out);
}
/* Rollback sentinel controls: victim expert ID zero and absent victim (-1). */
static void test_f01_rollback_sentinels(void) {
    int idx[24]; float val[24], wt[24]; int cnt[EXPERTS + 1], tok[24];
    make_pair_routing(idx, val, cnt, tok, wt);
    float *x = make_x();
    float *out = calloc((size_t)12 * HIDDEN, sizeof(float));
    int e1 = -1, e2 = -1;
    /* Victim eid 0: cap=2, resident {0,9} with 9 pinned; both pair experts
     * absent so A evicts the only victim (eid 0), then B finds no victim ->
     * A's rollback must restore eid 0 (sentinel 0 must not be confused with
     * "no victim"). */
    const int ids0[2] = {0, 9};
    diag_reset(); if (setup_gguf(2, ids0, 2)) { check(0, "setup_gguf_failed"); return; }
    M.is_pinned[9] = 1; slots[1].pinned = 1;
    C31Result res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
    check(res == C31_REFUSED && c31_diag.refusal[C31_REF_NOT_RESIDENT] == 1 &&
          M.cache[0].slot_by_expert[0] == 0 && slots[0].eid == 0 &&
          M.cache[0].slot_by_expert[9] == 1 && cache_index_consistent(1) &&
          c31_diag.prep_rollbacks == 0, "f01_rollback_victim_eid_zero_admission");
    teardown_gguf();
    /* Direct rollback unit control with victim eid 0 (tests the explicit
     * victim flag rather than an eid >= 0 / eid != 0 sentinel). */
    diag_reset(); if (setup_gguf(2, ids0, 2)) { check(0, "setup_gguf_failed"); return; }
    int saved_used0 = slots[0].used;
    pthread_mutex_lock(&g_pilot_mx);
    cache_hide(&M, 0, &slots[0]);
    C31Ownership ro; memset(&ro, 0, sizeof ro);
    ro.s[0] = &slots[0]; ro.reserved[0] = 1; ro.victim[0] = 1;
    ro.victim_eid[0] = 0; ro.victim_pinned[0] = 0; ro.victim_used[0] = saved_used0;
    c31_owned_rollback(&M, 0, &ro, 0, 1);
    pthread_mutex_unlock(&g_pilot_mx);
    check(M.cache[0].slot_by_expert[0] == 0 && slots[0].eid == 0 &&
          slots[0].used == saved_used0 && M.cache[0].n == 2 &&
          cache_index_consistent(1) && c31_diag.prep_rollbacks == 1,
          "f01_rollback_victim_eid_zero_direct");
    teardown_gguf();
    /* Absent victim (-1): free-slot reservation rolled back deterministically. */
    const int ids1[1] = {9};
    if (g_zc == 0) {
        diag_reset(); if (setup_gguf(4, ids1, 1)) { check(0, "setup_gguf_failed"); return; }
        c31_qual_slot_alloc_fail = 2;
        res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
        c31_qual_slot_alloc_fail = 0;
        check(res == C31_REFUSED && M.cache[0].n == 1 &&
              slots[1].eid == -1 && slot_storage_empty(&slots[1]) &&
              slots[2].eid == -1 && slot_storage_empty(&slots[2]) &&
              c31_qual_slot_alloc_attempts == 2 &&
              c31_qual_slot_alloc_successes == 1 &&
              cache_index_consistent(1) && c31_diag.prep_rollbacks == 2,
              "f01_second_allocation_rollback_absent_victim_minus_one");
        teardown_gguf();
    } else {
        skip("f01_second_allocation_rollback_absent_victim_minus_one",
             "zero-copy mmap path performs no per-slot weight allocation");
    }
    free(x); free(out);
}
/* Negative control: the leak detector must reject the baseline symptom. */
static void test_f01_negative_leak_detector(void) {
    const int ids[2] = {3, 7};
    diag_reset(); if (setup_gguf(4, ids, 2)) { check(0, "setup_gguf_failed"); return; }
    int detected_before = detect_leaked_holds(3, 7);
    slot_hold(&slots[0]); slot_hold(&slots[1]);   /* inject baseline F01 leak */
    int detected_after = detect_leaked_holds(3, 7);
    check(detected_before == 0 && detected_after == 1,
          "f01_negative_control_detects_leaked_holds");
    slot_release(&slots[1]); slot_release(&slots[0]);
    teardown_gguf();
}

/* ---------------- F02/F03: queue and in-flight load ownership ------------- */
typedef struct { int layer, eid; long delay_us; } pilot_arg;
static void *delayed_pilot_realload(void *p) {
    pilot_arg *a = (pilot_arg *)p;
    if (a->delay_us > 0) usleep(a->delay_us);
    pilot_realload(&M, a->layer, a->eid);
    return NULL;
}
static void test_f03_queued_pair_refusal(void) {
    const int ids[1] = {9};
    diag_reset(); if (setup_gguf(4, ids, 1)) { check(0, "setup_gguf_failed"); return; }
    int idx[24]; float val[24], wt[24]; int cnt[EXPERTS + 1], tok[24];
    make_pair_routing(idx, val, cnt, tok, wt);
    float *x = make_x(); float *out = calloc((size_t)12 * HIDDEN, sizeof(float));
    int e1 = -1, e2 = -1;
    /* Deterministic PILOT queue entry for pair expert A=3, through actual
     * pilot_q / pilot_realload implementation. */
    pthread_mutex_lock(&g_pilot_mx);
    M.is_queued[0 * EXPERTS + 3] = 1;
    pilot_q[pilot_w & 4095].l = 0; pilot_q[pilot_w & 4095].e = 3;
    __atomic_store_n(&pilot_w, pilot_w + 1, __ATOMIC_RELEASE);
    pthread_mutex_unlock(&g_pilot_mx);
    pilot_arg pa = {0, 3, 60000};
    pthread_t th; pthread_create(&th, NULL, delayed_pilot_realload, &pa);
    C31Result res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
    pthread_join(th, NULL);
    check(res == C31_REFUSED && c31_diag.refusal[C31_REF_QUEUED] == 1 &&
          !detect_leaked_holds(3, 7) && cache_index_consistent(1) &&
          M.is_queued[3] == 0 && M.cache[0].slot_by_expert[3] >= 0,
          "f03_queued_pair_expert_refused_no_duplicate");
    teardown_gguf(); free(x); free(out);
}
typedef struct { int ready; int release; int slot_i; int eid; int published; } inflight_arg;
static void *inflight_loader(void *p) {
    inflight_arg *a = (inflight_arg *)p;
    pthread_mutex_lock(&g_pilot_mx);
    LCache *lc = &M.cache[0];
    a->slot_i = lc->n++;
    Slot *s = &lc->slots[a->slot_i];
    memset(s, 0, sizeof *s); s->eid = -1;
    slot_ensure_allocated(&M, 0, s);
    cache_hide(&M, 0, s);
    s->used = ++M.clock;
    __atomic_store_n(&a->ready, 1, __ATOMIC_RELEASE);
    pthread_mutex_unlock(&g_pilot_mx);
    while (!__atomic_load_n(&a->release, __ATOMIC_ACQUIRE)) usleep(1000);
    load_expert_merged(&M, 0, a->eid, &lc->slots[a->slot_i]);
    pthread_mutex_lock(&g_pilot_mx);
    cache_publish(&M, 0, &lc->slots[a->slot_i], a->eid);
    a->published = 1;
    pthread_mutex_unlock(&g_pilot_mx);
    return NULL;
}
static void test_f03_loading_slot_refusal(void) {
    const int ids[1] = {9};
    diag_reset(); if (setup_gguf(4, ids, 1)) { check(0, "setup_gguf_failed"); return; }
    int idx[24]; float val[24], wt[24]; int cnt[EXPERTS + 1], tok[24];
    make_pair_routing(idx, val, cnt, tok, wt);
    float *x = make_x(); float *out = calloc((size_t)12 * HIDDEN, sizeof(float));
    inflight_arg ia = {0, 0, -1, 19, 0};
    pthread_t th; pthread_create(&th, NULL, inflight_loader, &ia);
    while (!__atomic_load_n(&ia.ready, __ATOMIC_ACQUIRE)) usleep(1000);
    int e1 = -1, e2 = -1;
    C31Result res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
    __atomic_store_n(&ia.release, 1, __ATOMIC_RELEASE);
    pthread_join(th, NULL);
    check(res == C31_REFUSED && c31_diag.refusal[C31_REF_LOADING] == 1 &&
          ia.published == 1 && !detect_leaked_holds(3, 7) &&
          cache_index_consistent(1) && M.cache[0].slot_by_expert[19] == ia.slot_i,
          "f03_in_flight_loading_slot_refused_no_duplicate");
    teardown_gguf(); free(x); free(out);
}
static int g_pilot_during_own_load_ran;
static void pilot_during_own_load_hook(void) {
    /* Runs after C31 reserved both absent experts (eid<0), before C31's
     * loads. PILOT must not evict or duplicate the reserved slots. */
    g_pilot_during_own_load_ran++;
    M.is_queued[19] = 1;
    pilot_realload(&M, 0, 19);
    M.is_queued[19] = 0;
}
static void test_f03_pilot_during_experimental_reservation(void) {
    diag_reset(); if (setup_gguf(4, NULL, 0)) { check(0, "setup_gguf_failed"); return; }
    int idx[24]; float val[24], wt[24]; int cnt[EXPERTS + 1], tok[24];
    make_pair_routing(idx, val, cnt, tok, wt);
    float *x = make_x(); float *out = calloc((size_t)12 * HIDDEN, sizeof(float));
    int e1 = -1, e2 = -1;
    g_pilot_during_own_load_ran = 0;
    install_hooks(pilot_during_own_load_hook, NULL);
    C31Result res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
    install_hooks(NULL, NULL);
    check(res == C31_COMPLETED && g_pilot_during_own_load_ran == 1 &&
          M.cache[0].n == 3 && M.cache[0].slot_by_expert[3] >= 0 &&
          M.cache[0].slot_by_expert[7] >= 0 && M.cache[0].slot_by_expert[19] >= 0 &&
          slot_bytes_match(&slots[M.cache[0].slot_by_expert[3]], 3) &&
          slot_bytes_match(&slots[M.cache[0].slot_by_expert[7]], 7) &&
          slot_bytes_match(&slots[M.cache[0].slot_by_expert[19]], 19) &&
          !detect_leaked_holds(3, 7) && cache_index_consistent(1),
          "f03_pilot_during_experimental_load_no_loss");
    teardown_gguf(); free(x); free(out);
}

/* ---------------- F04: busy slots and representation --------------------- */
static void *g_saved_b_gqe;
static void tamper_b_weight_pointer(void) {
    Slot *sb = slot_indexed(&M, 0, 7);
    if (sb) { g_saved_b_gqe = sb->gqe; sb->gqe = NULL; }
}
static void test_f04_busy_and_representation(void) {
    int idx[24]; float val[24], wt[24]; int cnt[EXPERTS + 1], tok[24];
    make_pair_routing(idx, val, cnt, tok, wt);
    float *x = make_x(); float *out = calloc((size_t)12 * HIDDEN, sizeof(float));
    int e1 = -1, e2 = -1;
    /* busy A */
    const int ids[2] = {3, 7};
    diag_reset(); if (setup_gguf(4, ids, 2)) { check(0, "setup_gguf_failed"); return; }
    Slot *ha = expert_hold(&M, 0, 3);
    C31Result res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
    slot_release(ha);
    check(res == C31_REFUSED && c31_diag.refusal[C31_REF_BUSY] == 1 &&
          cache_index_consistent(1), "f04_busy_a_refused");
    teardown_gguf();
    /* busy B */
    diag_reset(); if (setup_gguf(4, ids, 2)) { check(0, "setup_gguf_failed"); return; }
    Slot *hb = expert_hold(&M, 0, 7);
    res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
    slot_release(hb);
    check(res == C31_REFUSED && c31_diag.refusal[C31_REF_BUSY] == 1 &&
          cache_index_consistent(1), "f04_busy_b_refused");
    teardown_gguf();
    /* representation gate (hybrid/weight pointer invariants preserved) */
    diag_reset(); if (setup_gguf(4, ids, 2)) { check(0, "setup_gguf_failed"); return; }
    int64_t saved = M.gqx[0].hb_g;
    M.gqx[0].hb_g += 1;
    res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
    M.gqx[0].hb_g = saved;
    check(res == C31_REFUSED && c31_diag.refusal[C31_REF_REPRESENTATION] == 1 &&
          c31_diag.prep_loads == 0 && cache_index_consistent(1),
          "f04_representation_gate_before_preparation");
    teardown_gguf();
    /* post-acquisition, pre-dispatch representation check */
    if (g_zc == 0) {
        diag_reset(); if (setup_gguf(4, NULL, 0)) { check(0, "setup_gguf_failed"); return; }
        install_hooks(NULL, tamper_b_weight_pointer);
        res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
        install_hooks(NULL, NULL);
        check(res == C31_REFUSED && c31_diag.refusal[C31_REF_REPRESENTATION] == 1 &&
              c31_diag.prep_loads == 2 && !detect_leaked_holds(3, 7) &&
              cache_index_consistent(1) && c31_diag.prep_owned_releases == 2,
              "f04_post_acquire_pre_dispatch_representation_refused");
        teardown_gguf();
    } else {
        skip("f04_post_acquire_pre_dispatch_representation_refused",
             "zero-copy mmap path has no per-slot gqe pointer to tamper");
    }
    free(x); free(out);
}

/* ---------------- F05: canonical accounting reconciliation --------------- */
static void test_f05_accounting(void) {
    int idx[24]; float val[24], wt[24]; int cnt[EXPERTS + 1], tok[24];
    make_pair_routing(idx, val, cnt, tok, wt);
    float *x = make_x(); float *out = calloc((size_t)12 * HIDDEN, sizeof(float));
    const int ids[1] = {3};   /* A resident, B absent */
    /* Acquisition path */
    diag_reset(); if (setup_gguf(4, ids, 1)) { check(0, "setup_gguf_failed"); return; }
    if (M.ehit) memset(M.ehit[0], 0, EXPERTS);
    unsigned long long hits0 = M.hits, miss0 = M.miss;
    double disk0 = M.t_disk; int clock0 = M.clock;
    int e1 = -1, e2 = -1;
    C31Result res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
    int acq_ok = res == C31_COMPLETED && M.hits == hits0 + 1 && M.miss == miss0 + 1 &&
                 M.t_disk > disk0 && M.ehit && M.ehit[0][3] == 1 && M.ehit[0][7] == 1 &&
                 slots[0].used > clock0 && slots[1].used > clock0 &&
                 c31_diag.prep_hits == 1 && c31_diag.prep_misses == 1 &&
                 c31_diag.prep_loads == 1 && c31_diag.prep_ehit_marks == 2 &&
                 c31_diag.prep_owned_releases == 2 && c31_diag.completed_pairs == 1 &&
                 cache_index_consistent(1) &&
                 slot_bytes_match(&slots[0], 3) && slot_bytes_match(&slots[1], 7);
    check(acq_ok, "f05_acquisition_accounting_contract");
    teardown_gguf();
    /* Canonical reference under the identical initial cache state */
    diag_reset(); if (setup_gguf(4, ids, 1)) { check(0, "setup_gguf_failed"); return; }
    if (M.ehit) memset(M.ehit[0], 0, EXPERTS);
    hits0 = M.hits; miss0 = M.miss; disk0 = M.t_disk; clock0 = M.clock;
    Slot *ca = expert_hold(&M, 0, 3); slot_release(ca);
    Slot *cb = expert_hold(&M, 0, 7); slot_release(cb);
    check(M.hits == hits0 + 1 && M.miss == miss0 + 1 && M.t_disk > disk0 &&
          M.ehit && M.ehit[0][3] == 1 && M.ehit[0][7] == 1 &&
          slots[0].used > clock0 && slots[1].used > clock0 &&
          cache_index_consistent(1), "f05_canonical_accounting_reference");
    teardown_gguf();
    /* Refusal followed by canonical execution: preparation cost is recorded
     * separately and never misrepresented as zero. */
    diag_reset(); if (setup_gguf(4, ids, 1)) { check(0, "setup_gguf_failed"); return; }
    hits0 = M.hits; miss0 = M.miss; disk0 = M.t_disk;
    c31_qual_pthread_create_fail = 1;
    res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
    c31_qual_pthread_create_fail = 0;
    int prep_recorded = res == C31_REFUSED && c31_diag.prep_hits == 1 &&
                        c31_diag.prep_misses == 1 && c31_diag.prep_loads == 1 &&
                        c31_diag.prep_ehit_marks == 2 && c31_diag.prep_refusals == 1 &&
                        c31_diag.completed_pairs == 0 && M.t_disk > disk0;
    ca = expert_hold(&M, 0, 3); slot_release(ca);
    cb = expert_hold(&M, 0, 7); slot_release(cb);
    /* Prep hit on A + prep miss/load on B were already recorded; canonical
     * continuation then hits both A and B (B now resident) -> +3 hits, +1 miss. */
    check(prep_recorded && M.hits == hits0 + 3 && M.miss == miss0 + 1 &&
          cache_index_consistent(1), "f05_refusal_preparation_cost_recorded");
    teardown_gguf();
    free(x); free(out);
}

/* ---------------- F06: bounded allocation fault injection ---------------- */
static void test_f06_allocation_and_rollback(void) {
    int idx[24]; float val[24], wt[24]; int cnt[EXPERTS + 1], tok[24];
    make_pair_routing(idx, val, cnt, tok, wt);
    float *x = make_x(); float *out = calloc((size_t)12 * HIDDEN, sizeof(float));
    int e1 = -1, e2 = -1;
    if (g_zc == 0) {
        const int ids[1] = {9};
        diag_reset(); if (setup_gguf(4, ids, 1)) { check(0, "setup_gguf_failed"); return; }
        c31_qual_slot_alloc_fail = 1;   /* bounded deterministic fault */
        C31Result res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
        c31_qual_slot_alloc_fail = 0;
        check(res == C31_REFUSED && c31_diag.refusal[C31_REF_SLOT_ALLOC] == 1 &&
              M.cache[0].n == 1 && cache_index_consistent(1) &&
              c31_qual_slot_alloc_attempts == 1 &&
              c31_qual_slot_alloc_successes == 0 &&
              c31_diag.prep_rollbacks == 1, "f06_recoverable_slot_allocation_refusal");
        teardown_gguf();
    } else {
        skip("f06_recoverable_slot_allocation_refusal",
             "zero-copy mmap path performs no per-slot weight allocation");
    }
    diag_reset(); if (setup_gguf(4, NULL, 0)) { check(0, "setup_gguf_failed"); return; }
    c31_qual_scratch_alloc_fail = 1;
    C31Result res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
    c31_qual_scratch_alloc_fail = 0;
    check(res == C31_REFUSED && c31_diag.refusal[C31_REF_SCRATCH_OOM] == 1 &&
          cache_index_consistent(1) && c31_diag.prep_owned_releases == 2,
          "f06_recoverable_scratch_allocation_refusal");
    teardown_gguf();
    diag_reset(); if (setup_gguf(4, NULL, 0)) { check(0, "setup_gguf_failed"); return; }
    c31_qual_scratch_alloc_fail = 2;
    res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
    c31_qual_scratch_alloc_fail = 0;
    check(res == C31_REFUSED && c31_diag.refusal[C31_REF_SCRATCH_OOM] == 1 &&
          c31_qual_scratch_alloc_attempts == 2 &&
          c31_qual_scratch_alloc_successes == 1 &&
          cache_index_consistent(1) && c31_diag.prep_owned_releases == 2 &&
          c31_diag.completed_pairs == 0 && !detect_leaked_holds(3, 7),
          "f06_second_scratch_allocation_refusal");
    teardown_gguf();
    free(x); free(out);
}
static void test_f07_runtime_envelope_refusal(void) {
    const int ids[2] = {3, 7};
    int idx[24]; float val[24], wt[24]; int cnt[EXPERTS + 1], tok[24];
    make_pair_routing(idx, val, cnt, tok, wt);
    float *x = make_x();
    float *out = calloc((size_t)12 * HIDDEN, sizeof(float));
    int e1 = -1, e2 = -1;
    int saved_pilot = g_pilot;

    diag_reset(); if (setup_gguf(4, ids, 2)) { check(0, "setup_gguf_failed"); return; }
    int saved_gguf = g_gguf;
    g_gguf = 0;
    C31Result res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x,
                                               cnt, tok, wt, out, &e1, &e2);
    g_gguf = saved_gguf;
    check(res == C31_REFUSED &&
          c31_diag.refusal[C31_REF_RUNTIME_ENVELOPE] == 1 &&
          c31_diag.prep_misses == 0 && cache_index_consistent(1),
          "f07_non_gguf_runtime_envelope_refused");
    teardown_gguf();

    diag_reset(); if (setup_gguf(4, ids, 2)) { check(0, "setup_gguf_failed"); return; }
    g_pilot = 1;
    res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x,
                                   cnt, tok, wt, out, &e1, &e2);
    check(res == C31_REFUSED &&
          c31_diag.refusal[C31_REF_RUNTIME_ENVELOPE] == 1 &&
          c31_diag.prep_misses == 0 && cache_index_consistent(1),
          "f07_pilot_producer_runtime_envelope_refused");
    g_pilot = 0;
    teardown_gguf();

    diag_reset(); if (setup_gguf(4, ids, 2)) { check(0, "setup_gguf_failed"); return; }
    M.hybrid_hot_n = 1;
    res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x,
                                   cnt, tok, wt, out, &e1, &e2);
    check(res == C31_REFUSED &&
          c31_diag.refusal[C31_REF_RUNTIME_ENVELOPE] == 1 &&
          c31_diag.prep_misses == 0 && cache_index_consistent(1),
          "f07_hybrid_promotion_runtime_envelope_refused");
    M.hybrid_hot_n = 0;
    teardown_gguf();

    diag_reset(); if (setup_gguf(4, ids, 2)) { check(0, "setup_gguf_failed"); return; }
    int saved_hg = M.gqx[0].hg;
    M.gqx[0].hg = GQ_IQ3_XXS;
    res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x,
                                   cnt, tok, wt, out, &e1, &e2);
    M.gqx[0].hg = saved_hg;
    check(res == C31_REFUSED &&
          c31_diag.refusal[C31_REF_RUNTIME_ENVELOPE] == 1 &&
          c31_diag.prep_misses == 0 && cache_index_consistent(1),
          "f07_interleaved_held_rows_runtime_envelope_refused");
    teardown_gguf();
    g_pilot = saved_pilot;
    free(x); free(out);
}

/* ---------------- F02: gate evaluation and independent-process arms ------ */
static const int ALL_GROUPS[9] = {4, 11, 13, 14, 15, 25, 28, 30, 31};
static const int OTHER_GROUPS[7] = {13, 14, 15, 25, 28, 30, 31};
static void make_realistic_routing(int idx[12 * TOPK], float val[12 * TOPK]) {
    memset(idx, -1, sizeof(int) * 12 * TOPK);
    for (int r = 0; r < 12; r++) {
        idx[r * TOPK + 0] = 4;  val[r * TOPK + 0] = 0.30f + 0.01f * r;
        idx[r * TOPK + 1] = 11; val[r * TOPK + 1] = 0.50f + 0.01f * r;
        for (int k = 2; k < TOPK; k++) {
            int g = (r * 3 + k - 2) % 7;
            idx[r * TOPK + k] = OTHER_GROUPS[g];
            val[r * TOPK + k] = 0.20f + 0.01f * r + 0.003f * k;
        }
    }
}
static int make_count_routing(const int *experts, const int *widths, int groups,
                              int idx[12 * TOPK], float val[12 * TOPK]) {
    int rows[ROWS] = {0}, assigned[ROWS][groups];
    memset(assigned, 0, sizeof assigned);
    memset(idx, -1, sizeof(int) * ROWS * TOPK);
    memset(val, 0, sizeof(float) * ROWS * TOPK);
    int total = 0;
    for (int g = 0; g < groups; g++) {
        if (widths[g] < 0 || widths[g] > ROWS) return 0;
        total += widths[g];
        for (int j = 0; j < widths[g]; j++) {
            int best = -1, best_load = TOPK + 1, start = (g * 5 + j * 3) % ROWS;
            for (int step = 0; step < ROWS; step++) {
                int r = (start + step) % ROWS;
                if (assigned[r][g] || rows[r] >= TOPK) continue;
                if (rows[r] < best_load) { best = r; best_load = rows[r]; }
            }
            if (best < 0) return 0;
            assigned[best][g] = 1;
            idx[best * TOPK + rows[best]] = experts[g];
            val[best * TOPK + rows[best]] =
                0.20f + (float)((best * 11 + g * 3) % 29) * 0.001f;
            rows[best]++;
        }
    }
    if (total != ROWS * TOPK) return 0;
    for (int r = 0; r < ROWS; r++) if (rows[r] != TOPK) return 0;
    return 1;
}

typedef struct {
    int experts[14], widths[14], groups, position;
} AdjacentScenario;
static int adjacent_scenario(const char *name, AdjacentScenario *s) {
    memset(s, 0, sizeof *s);
    s->position = -1;
    if (!strcmp(name, "prefix") || !strcmp(name, "unsupported") || !strcmp(name, "gated") ||
        !strcmp(name, "invalid-policy")) {
        const int e[9] = {4, 11, 13, 14, 15, 25, 28, 30, 31};
        const int w[9] = {11, 11, 11, 11, 11, 11, 10, 10, 10};
        memcpy(s->experts, e, sizeof e); memcpy(s->widths, w, sizeof w);
        s->groups = 9; s->position = 0;
    } else if (!strcmp(name, "later") || !strncmp(name, "later-", 6)) {
        const int e[9] = {4, 11, 13, 14, 15, 25, 28, 30, 31};
        const int w[9] = {7, 12, 11, 11, 11, 11, 11, 11, 11};
        memcpy(s->experts, e, sizeof e); memcpy(s->widths, w, sizeof w);
        s->groups = 9; s->position = 1;
    } else if (!strcmp(name, "asymmetric")) {
        const int e[9] = {4, 11, 13, 14, 15, 25, 28, 30, 31};
        const int w[9] = {10, 8, 11, 11, 11, 11, 11, 11, 12};
        memcpy(s->experts, e, sizeof e); memcpy(s->widths, w, sizeof w);
        s->groups = 9; s->position = 0;
    } else if (!strcmp(name, "nonconsecutive")) {
        for (int i = 0; i < 13; i++) s->experts[i] = i;
        const int w[13] = {8, 7, 8, 7, 8, 7, 8, 7, 8, 7, 8, 7, 6};
        memcpy(s->widths, w, sizeof w); s->groups = 13;
    } else if (!strcmp(name, "none")) {
        for (int i = 0; i < 14; i++) s->experts[i] = i;
        for (int i = 0; i < 12; i++) s->widths[i] = 7;
        s->widths[12] = s->widths[13] = 6;
        s->groups = 14;
    } else return 0;
    return 1;
}

static int run_adjacent_arm(const char *scenario, const char *out_path) {
    AdjacentScenario s;
    if (!adjacent_scenario(scenario, &s)) return 2;
    int idx[ROWS * TOPK]; float val[ROWS * TOPK];
    if (!make_count_routing(s.experts, s.widths, s.groups, idx, val)) return 3;
    int residents[MAX_CAP], nres = 0;
    int keep_pair_resident = !strcmp(scenario, "gated") ||
                             !strcmp(scenario, "invalid-policy");
    for (int i = 0; i < s.groups; i++) {
        if (s.position >= 0 && !keep_pair_resident &&
            (i == s.position || i == s.position + 1)) continue;
        if (nres < MAX_CAP) residents[nres++] = s.experts[i];
    }
    int cap = s.groups < MAX_CAP ? s.groups : MAX_CAP;
    diag_reset();
    if (setup_gguf(cap, residents, nres)) { check(0, "setup_gguf_failed"); return 2; }
    g_pilot = 0; M.hybrid_hot_n = 0;
    if (!strcmp(scenario, "later-slot")) c31_qual_slot_alloc_fail = 1;
    if (!strcmp(scenario, "later-scratch")) c31_qual_scratch_alloc_fail = 2;
    if (!strcmp(scenario, "later-helper")) c31_qual_pthread_create_fail = 1;
    if (!strcmp(scenario, "later-postfail"))
        c31_qual_fail_body_eid = s.experts[s.position];
    float *x = make_x();
    float *out = calloc((size_t)ROWS * HIDDEN, sizeof(float));
    if (!x || !out) return 4;
    if (!strcmp(scenario, "unsupported")) g_q36_prefill_timing = NULL;
    moe_gq_run(&M, 0, x, ROWS, out, idx, val);
    if (c31_dry_mode() && c31_acquire_mode() && c31_pair_policy() == C31_PAIR_ADJACENT) {
        int unsupported = !strcmp(scenario, "unsupported");
        if (c31_diag.adjacent_calls != 1 ||
            c31_diag.adjacent_prefill != (unsigned)!unsupported ||
            c31_diag.adjacent_unsupported != (unsigned)unsupported ||
            c31_diag.adjacent_prefill != c31_diag.adjacent_no_candidate + c31_diag.adjacent_with_candidate ||
            c31_diag.adjacent_with_candidate != c31_diag.selected_prefix + c31_diag.selected_later ||
            c31_diag.selected_pair_samples != c31_diag.adjacent_with_candidate ||
            c31_diag.attempts != c31_diag.adjacent_with_candidate ||
            c31_diag.completed_pairs != c31_diag.completed_prefix + c31_diag.completed_later ||
            (unsupported && (c31_diag.structural_candidates || c31_diag.prep_time_samples)))
            return 8;
    }
    int observed_widths[EXPERTS] = {0};
    for (int i = 0; i < ROWS * TOPK; i++)
        if (idx[i] >= 0) observed_widths[idx[i]]++;
    FILE *f = fopen(out_path, "wb");
    if (!f) return 5;
    int wrote = fwrite(out, sizeof(float), (size_t)ROWS * HIDDEN, f) ==
                (size_t)ROWS * HIDDEN;
    fclose(f);
    char report_path[1024];
    snprintf(report_path, sizeof report_path, "%s.report", out_path);
    f = fopen(report_path, "w");
    if (!f) return 6;
    fprintf(f, "{\"pair_completed\":%d,\"completed_pairs\":%llu,"
               "\"completed_acquisition_pairs\":%llu,\"attempts\":%llu,"
               "\"refused\":%llu,\"postdispatch_failures\":%llu,"
               "\"prep_refusals\":%llu,\"prep_misses\":%llu,\"prep_loads\":%llu,"
               "\"prep_owned_releases\":%llu,\"before\":%llu,\"after\":%llu,"
               "\"candidates\":%llu,\"selected_samples\":%llu,\"position\":%d,"
               "\"cache_ok\":%d,\"holds_ok\":%d,\"pair0\":%d,\"pair1\":%d,"
               "\"width0\":%d,\"width1\":%d,\"canon_count\":%d,\"canon_order\":[",
            c31_qual_pair_completed, c31_diag.completed_pairs,
            c31_diag.completed_acquisition_pairs, c31_diag.attempts,
            c31_diag.refused, c31_diag.postdispatch_failures,
            c31_diag.prep_refusals, c31_diag.prep_misses, c31_diag.prep_loads,
            c31_diag.prep_owned_releases, c31_diag.canonical_before_pair_groups,
            c31_diag.canonical_after_pair_groups, c31_diag.structural_candidates,
            c31_diag.selected_pair_samples,
            c31_diag.selected_pair_samples ? c31_diag.selected_position_min : -1,
            cache_index_consistent(1), no_busy_slots(),
            c31_qual_pair_order_count > 0 ? c31_qual_pair_order[0] : -1,
            c31_qual_pair_order_count > 1 ? c31_qual_pair_order[1] : -1,
            s.position >= 0 ? observed_widths[s.experts[s.position]] : -1,
            s.position >= 0 ? observed_widths[s.experts[s.position + 1]] : -1,
            c31_qual_adjacent_canonical_count);
    for (int i = 0; i < c31_qual_adjacent_canonical_count; i++)
        fprintf(f, "%s%d", i ? "," : "", c31_qual_adjacent_canonical_order[i]);
    fprintf(f, "]}\n");
    fclose(f);
    free(x); free(out);
    teardown_gguf();
    return wrote ? 0 : 7;
}
static int second_slot_rollback_snapshot_ok;
static void capture_second_slot_rollback_snapshot(void) {
    LCache *lc = &M.cache[0];
    int ok = lc->n == 7 && lc->cap == 9;
    for (int i = 0; i < lc->n; i++) {
        int found = 0;
        if (slots[i].busy != 0 || slots[i].eid < 0) ok = 0;
        for (int k = 0; k < 7; k++) if (slots[i].eid == OTHER_GROUPS[k]) found = 1;
        if (!found) ok = 0;
    }
    for (int i = lc->n; i < lc->cap; i++)
        if (slots[i].eid != -1 || !slot_storage_empty(&slots[i])) ok = 0;
    for (int k = 0; k < 7; k++) {
        int i = lc->slot_by_expert[OTHER_GROUPS[k]];
        if (i < 0 || i >= lc->n || slots[i].eid != OTHER_GROUPS[k]) ok = 0;
    }
    second_slot_rollback_snapshot_ok = ok;
}
static void test_second_slot_allocation_continuation(void) {
    int idx[12 * TOPK]; float val[12 * TOPK];
    make_realistic_routing(idx, val);
    float *x = make_x();
    float *reference = calloc((size_t)12 * HIDDEN, sizeof(float));
    float *actual = calloc((size_t)12 * HIDDEN, sizeof(float));
    setenv("COLI_C31_DRY", "0", 1);
    setenv("COLI_C31_ACQUIRE", "0", 1);
    diag_reset(); if (setup_gguf(9, ALL_GROUPS, 9)) { check(0, "setup_gguf_failed"); return; }
    if (g_zc != 0) {
        skip("second_slot_allocation_rollback_and_continuation",
             "zero-copy mmap path performs no per-slot weight allocation");
        teardown_gguf();
        free(x); free(reference); free(actual);
        return;
    }
    g_pilot = 0;
    moe_gq_run(&M, 0, x, 12, reference, idx, val);
    teardown_gguf();

    diag_reset(); if (setup_gguf(9, OTHER_GROUPS, 7)) { check(0, "setup_gguf_failed"); return; }
    g_pilot = 0;
    M.hybrid_hot_n = 0;
    setenv("COLI_C31_DRY", "1", 1);
    setenv("COLI_C31_ACQUIRE", "1", 1);
    second_slot_rollback_snapshot_ok = 0;
    c31_qual_slot_alloc_frees = 0;
    c31_qual_after_slot_alloc_rollback_cb = capture_second_slot_rollback_snapshot;
    c31_qual_slot_alloc_fail = 2;
    moe_gq_run(&M, 0, x, 12, actual, idx, val);
    c31_qual_slot_alloc_fail = 0;
    c31_qual_after_slot_alloc_rollback_cb = NULL;
    check(second_slot_rollback_snapshot_ok &&
          c31_qual_slot_alloc_attempts == 2 &&
          c31_qual_slot_alloc_successes == 1 &&
          c31_qual_slot_alloc_frees == 1 &&
          c31_diag.refusal[C31_REF_SLOT_ALLOC] == 1 &&
          c31_diag.prep_rollbacks == 2 &&
          c31_diag.prep_owned_releases == 0 &&
          c31_diag.completed_pairs == 0 &&
          cache_index_consistent(1) && !detect_leaked_holds(4, 11) &&
          memcmp(reference, actual, (size_t)12 * HIDDEN * sizeof(float)) == 0,
          "second_slot_allocation_rollback_and_canonical_continuation");
    teardown_gguf();
    setenv("COLI_C31_DRY", "0", 1);
    setenv("COLI_C31_ACQUIRE", "0", 1);
    free(x); free(reference); free(actual);
}
static void test_second_scratch_allocation_continuation(void) {
    int idx[12 * TOPK]; float val[12 * TOPK];
    make_realistic_routing(idx, val);
    float *x = make_x();
    float *reference = calloc((size_t)12 * HIDDEN, sizeof(float));
    float *actual = calloc((size_t)12 * HIDDEN, sizeof(float));
    setenv("COLI_C31_DRY", "0", 1);
    setenv("COLI_C31_ACQUIRE", "0", 1);
    diag_reset(); if (setup_gguf(9, ALL_GROUPS, 9)) { check(0, "setup_gguf_failed"); return; }
    g_pilot = 0;
    moe_gq_run(&M, 0, x, 12, reference, idx, val);
    teardown_gguf();

    diag_reset(); if (setup_gguf(9, OTHER_GROUPS, 7)) { check(0, "setup_gguf_failed"); return; }
    g_pilot = 0;
    M.hybrid_hot_n = 0;
    setenv("COLI_C31_DRY", "1", 1);
    setenv("COLI_C31_ACQUIRE", "1", 1);
    c31_qual_scratch_alloc_frees = 0;
    c31_qual_scratch_alloc_fail = 2;
    moe_gq_run(&M, 0, x, 12, actual, idx, val);
    c31_qual_scratch_alloc_fail = 0;
    check(c31_qual_scratch_alloc_attempts == 2 &&
          c31_qual_scratch_alloc_successes == 1 &&
    c31_qual_scratch_alloc_frees == 1 &&
          c31_diag.refusal[C31_REF_SCRATCH_OOM] == 1 &&
          c31_diag.prep_loads == 2 &&
          c31_diag.prep_owned_releases == 2 &&
          c31_diag.completed_pairs == 0 &&
          cache_index_consistent(1) && !detect_leaked_holds(4, 11) &&
          memcmp(reference, actual, (size_t)12 * HIDDEN * sizeof(float)) == 0,
          "second_scratch_allocation_refusal_and_canonical_continuation");
    teardown_gguf();
    setenv("COLI_C31_DRY", "0", 1);
    setenv("COLI_C31_ACQUIRE", "0", 1);
    free(x); free(reference); free(actual);
}
static void test_second_allocation_controls(void) {
    test_second_slot_allocation_continuation();
    test_second_scratch_allocation_continuation();
}
static int positive_participation_gate(int completed_pairs, int byte_identical) {
    return completed_pairs > 0 && byte_identical;
}
static void test_f02_live_gate(void) {
    unsetenv("COLI_C31_DRY"); unsetenv("COLI_C31_ACQUIRE");
    int d0 = c31_dry_mode(), a0 = c31_acquire_mode();
    setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_ACQUIRE", "1", 1);
    int d1 = c31_dry_mode(), a1 = c31_acquire_mode();
    unsetenv("COLI_C31_ACQUIRE");
    int d2 = c31_dry_mode(), a2 = c31_acquire_mode();
    unsetenv("COLI_C31_DRY");
    check(d0 == 0 && a0 == 0 && d1 == 1 && a1 == 1 && d2 == 1 && a2 == 0 &&
          c31_dry_mode() == 0, "f02_live_gate_no_caching");
}
/* Run one arm in an independent process; environment is established by the
 * parent before exec, before the first runtime evaluation of qwen36.c. */
static int run_arm(const char *arm, const char *out_path) {
    int all_resident = strcmp(arm, "A") == 0 || strcmp(arm, "B") == 0;
    int cap = 9;
    diag_reset();
    if (setup_gguf(cap, all_resident ? ALL_GROUPS : OTHER_GROUPS, all_resident ? 9 : 7)) { check(0, "setup_gguf_failed"); return 2; }
    int idx[12 * TOPK]; float val[12 * TOPK];
    make_realistic_routing(idx, val);
    float *x = make_x();
    float *out = calloc((size_t)12 * HIDDEN, sizeof(float));
    moe_gq_run(&M, 0, x, 12, out, idx, val);
    FILE *f = fopen(out_path, "wb");
    if (!f) return 2;
    fwrite(out, sizeof(float), (size_t)12 * HIDDEN, f);
    fclose(f);
    int order_ok = 1, n_groups = 0;
    int expected[9];
    if (!strcmp(arm, "B") || !strcmp(arm, "C")) {
        expected[0] = 4; expected[1] = 11;
        memcpy(expected + 2, OTHER_GROUPS, sizeof(int) * 7);
        n_groups = 9;
        int trace[16], n = 0;
        if (c31_qual_pair_order_count != 2 ||
            c31_qual_pair_order[0] != 4 || c31_qual_pair_order[1] != 11) order_ok = 0;
        trace[n++] = c31_qual_pair_order[0]; trace[n++] = c31_qual_pair_order[1];
        for (int i = 0; i < c31_qual_canonical_count && n < 16; i++)
            trace[n++] = c31_qual_canonical_order[i];
        if (n != 9) order_ok = 0;
        for (int i = 0; i < n && order_ok; i++) if (trace[i] != expected[i]) order_ok = 0;
    }
    /* Report to a sidecar file for parent verification */
    char rpt[1024]; snprintf(rpt, sizeof rpt, "%s.report", out_path);
    FILE *rf = fopen(rpt, "w");
    if (rf) {
        fprintf(rf, "{\"arm\":\"%s\",\"dry\":%d,\"acquire\":%d,"
                    "\"pair_completed\":%d,\"completed_pairs\":%llu,"
                    "\"prep_hits\":%llu,\"prep_misses\":%llu,\"prep_loads\":%llu,"
                    "\"prep_ehit_marks\":%llu,\"prep_owned_releases\":%llu,"
                    "\"canonical_after_pair_groups\":%llu,"
                    "\"hits\":%llu,\"miss\":%llu,\"t_disk_nonzero\":%d,"
                    "\"cache_ok\":%d,\"order_ok\":%d}\n",
                arm, c31_dry_mode(), c31_acquire_mode(), c31_qual_pair_completed,
                c31_diag.completed_pairs, c31_diag.prep_hits, c31_diag.prep_misses,
                c31_diag.prep_loads, c31_diag.prep_ehit_marks,
                c31_diag.prep_owned_releases, c31_diag.canonical_after_pair_groups,
                M.hits, M.miss, M.t_disk > 0.0, cache_index_consistent(1), order_ok);
        fclose(rf);
    }
    (void)n_groups;
    free(x); free(out);
    teardown_gguf();
    return 0;
}
typedef struct { int dry, acquire, pair_completed, cache_ok, order_ok;
                unsigned long long completed_pairs, prep_hits, prep_misses, prep_loads,
                                  prep_ehit_marks, prep_owned_releases,
                                  canonical_after_pair_groups, hits, miss;
                int t_disk_nonzero; } ArmReport;
static void parse_report(const char *path, ArmReport *r) {
    memset(r, 0, sizeof *r);
    FILE *f = fopen(path, "r");
    if (!f) return;
    char buf[1024];
    if (fgets(buf, sizeof buf, f)) {
        sscanf(buf, "{\"arm\":%*[^,],\"dry\":%d,\"acquire\":%d,\"pair_completed\":%d,"
                    "\"completed_pairs\":%llu,\"prep_hits\":%llu,\"prep_misses\":%llu,"
                    "\"prep_loads\":%llu,\"prep_ehit_marks\":%llu,"
                    "\"prep_owned_releases\":%llu,\"canonical_after_pair_groups\":%llu,"
                    "\"hits\":%llu,\"miss\":%llu,\"t_disk_nonzero\":%d,"
                    "\"cache_ok\":%d,\"order_ok\":%d}",
               &r->dry, &r->acquire, &r->pair_completed, &r->completed_pairs,
               &r->prep_hits, &r->prep_misses, &r->prep_loads,
               &r->prep_ehit_marks, &r->prep_owned_releases,
               &r->canonical_after_pair_groups, &r->hits, &r->miss,
               &r->t_disk_nonzero, &r->cache_ok, &r->order_ok);
    }
    fclose(f);
}
static float *read_output(const char *path) {
    float *buf = calloc((size_t)12 * HIDDEN, sizeof(float));
    FILE *f = fopen(path, "rb");
    if (f) { if (fread(buf, sizeof(float), (size_t)12 * HIDDEN, f) != (size_t)12 * HIDDEN) {} fclose(f); }
    return buf;
}
/* Spawn one arm in an independent process with env set before exec. */
static int spawn_arm(const char *self, const char *arm, const char *out_path,
                     int dry, int acquire) {
    pid_t pid = fork();
    if (pid == 0) {
        unsetenv("COLI_C31_DRY"); unsetenv("COLI_C31_ACQUIRE");
        if (dry) setenv("COLI_C31_DRY", "1", 1);
        if (acquire) setenv("COLI_C31_ACQUIRE", "1", 1);
        setenv("COLI_C31_DIAG", "1", 1);
        char *args[5] = { (char *)self, "--arm", (char *)arm, (char *)out_path, NULL };
        execv(self, args);
        _exit(127);
    }
    int status = 0;
    if (waitpid(pid, &status, 0) != pid) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}
static int spawn_adjacent_arm(const char *self, const char *scenario,
                              const char *out_path, const char *policy,
                              int dry, int acquire, const char *stderr_path) {
    pid_t pid = fork();
    if (pid == 0) {
        unsetenv("COLI_C31_DRY"); unsetenv("COLI_C31_ACQUIRE");
        unsetenv("COLI_C31_PAIR_POLICY");
        if (dry) setenv("COLI_C31_DRY", "1", 1);
        if (acquire) setenv("COLI_C31_ACQUIRE", "1", 1);
        if (policy) setenv("COLI_C31_PAIR_POLICY", policy, 1);
        setenv("COLI_C31_DIAG", "1", 1);
        setenv("Q36_GQ_ZC", "0", 1);
        setenv("OMP_DYNAMIC", "FALSE", 1);
        setenv("OMP_NUM_THREADS", "6", 1);
        if (stderr_path && !freopen(stderr_path, "w", stderr)) _exit(126);
        char *args[5] = {(char *)self, "--adjacent-arm",
                         (char *)scenario, (char *)out_path, NULL};
        execv(self, args);
        _exit(127);
    }
    int status = 0;
    if (waitpid(pid, &status, 0) != pid) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}
typedef struct {
    int pair_completed, pair0, pair1, width0, width1, position, cache_ok, holds_ok;
    int canonical_count, canonical_order[256];
    unsigned long long completed_pairs, acquired_pairs, attempts, refused;
    unsigned long long postdispatch_failures, prep_refusals, prep_misses, prep_loads;
    unsigned long long prep_owned_releases, before, after, candidates, selected_samples;
} AdjacentReport;
static int parse_adjacent_report(const char *path, AdjacentReport *r) {
    memset(r, 0, sizeof *r);
    r->position = r->pair0 = r->pair1 = r->width0 = r->width1 = -1;
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char buf[4096];
    int ok = fgets(buf, sizeof buf, f) != NULL;
    fclose(f);
    if (!ok) return 0;
    int n = sscanf(buf,
        "{\"pair_completed\":%d,\"completed_pairs\":%llu,"
        "\"completed_acquisition_pairs\":%llu,\"attempts\":%llu,"
        "\"refused\":%llu,\"postdispatch_failures\":%llu,"
        "\"prep_refusals\":%llu,\"prep_misses\":%llu,\"prep_loads\":%llu,"
        "\"prep_owned_releases\":%llu,\"before\":%llu,\"after\":%llu,"
        "\"candidates\":%llu,\"selected_samples\":%llu,\"position\":%d,"
        "\"cache_ok\":%d,\"holds_ok\":%d,\"pair0\":%d,\"pair1\":%d,"
        "\"width0\":%d,\"width1\":%d,\"canon_count\":%d",
        &r->pair_completed, &r->completed_pairs, &r->acquired_pairs,
        &r->attempts, &r->refused, &r->postdispatch_failures,
        &r->prep_refusals, &r->prep_misses, &r->prep_loads,
        &r->prep_owned_releases, &r->before, &r->after, &r->candidates,
        &r->selected_samples, &r->position, &r->cache_ok, &r->holds_ok,
        &r->pair0, &r->pair1, &r->width0, &r->width1,
        &r->canonical_count);
    if (n != 22) return 0;
    char *p = strstr(buf, "\"canon_order\":[");
    if (!p) return 0;
    p = strchr(p, '[');
    for (int i = 0; i < r->canonical_count; i++) {
        char *end = NULL;
        long value = strtol(p + 1, &end, 10);
        if (end == p + 1 || value < 0 || value >= EXPERTS) return 0;
        r->canonical_order[i] = (int)value;
        p = end;
        if (i + 1 < r->canonical_count && *p != ',') return 0;
    }
    return 1;
}
static int report_canonical_order_ok(const AdjacentScenario *s,
                                     const AdjacentReport *r, int completed) {
    int ci = 0;
    if (completed && s->position < 0) {
        if (r->canonical_count != s->groups - 2 ||
            r->pair0 != s->experts[0] || r->pair1 != s->experts[1]) return 0;
        for (int i = 2; i < s->groups; i++)
            if (r->canonical_order[i - 2] != s->experts[i]) return 0;
        return 1;
    }
    if (!completed) {
        if (r->canonical_count != s->groups) return 0;
        for (int i = 0; i < s->groups; i++)
            if (r->canonical_order[i] != s->experts[i]) return 0;
        return 1;
    }
    if (r->canonical_count != s->groups - 2 ||
        r->pair0 != s->experts[s->position] ||
        r->pair1 != s->experts[s->position + 1]) return 0;
    for (int i = 0; i < s->groups; i++) {
        if (i == s->position) { i++; continue; }
        if (ci >= r->canonical_count ||
            r->canonical_order[ci++] != s->experts[i]) return 0;
    }
    return ci == r->canonical_count;
}
static void qualify_adjacent_case(const char *self, const char *scenario,
                                  const char *policy, int dry, int acquire,
                                  int expected_position, int expected_candidates,
                                  int expected_completion, int expected_acquisition,
                                  int expected_refusal, int refusal_kind) {
    AdjacentScenario s;
    char tmp[512], ref_path[600], actual_path[600], ref_report[620], actual_report[620];
    char failure_path[620];
    const char *base = getenv("TMPDIR");
    snprintf(tmp, sizeof tmp, "%s/c31-05a-%s-XXXXXX",
             base && *base ? base : "/tmp", scenario);
    if (!mkdtemp(tmp)) { check(0, "adjacent_temp_directory"); return; }
    snprintf(ref_path, sizeof ref_path, "%s/reference.out", tmp);
    snprintf(actual_path, sizeof actual_path, "%s/actual.out", tmp);
    snprintf(ref_report, sizeof ref_report, "%s.report", ref_path);
    snprintf(actual_report, sizeof actual_report, "%s.report", actual_path);
    snprintf(failure_path, sizeof failure_path, "%s/failure.stderr", tmp);
    int ref_exit = spawn_adjacent_arm(self, scenario, ref_path, NULL, 0, 0, NULL);
    int actual_exit = spawn_adjacent_arm(self, scenario, actual_path, policy,
                                         dry, acquire,
                                         !strcmp(scenario, "later-postfail") ? failure_path : NULL);
    AdjacentReport ref, actual;
    int parsed = adjacent_scenario(scenario, &s) &&
                 parse_adjacent_report(ref_report, &ref) &&
                 parse_adjacent_report(actual_report, &actual);
    if (!strcmp(scenario, "later-postfail")) {
        FILE *f = fopen(failure_path, "r");
        char line[4096]; int summary_ok = 0;
        while (f && fgets(line, sizeof line, f)) {
            unsigned long long attempts, completed, before, after, failed;
            if (sscanf(line,
                "{\"kind\":\"c31_summary\",\"attempts\":%llu,"
                "\"completed_pairs\":%llu,\"cooperative_groups\":%*u,"
                "\"canonical_before_pair_groups\":%llu,"
                "\"canonical_after_pair_groups\":%llu,"
                "\"completed_acquisition_pairs\":%*u,\"refused\":%*u,"
                "\"postdispatch_failures\":%llu",
                &attempts, &completed, &before, &after, &failed) == 5)
                summary_ok = attempts == 1 && completed == 0 &&
                             before == 1 && after == 0 && failed == 1;
        }
        if (f) fclose(f);
        check(actual_exit == 1 && summary_ok,
              "adjacent_postdispatch_failure_exits_without_replay");
        unlink(ref_path); unlink(ref_report); unlink(actual_path);
        unlink(actual_report); unlink(failure_path); rmdir(tmp);
        return;
    }
    check(ref_exit == 0 && actual_exit == 0 && parsed,
          "adjacent_independent_processes_exit_and_report");
    if (!parsed) return;
    float *reference = read_output(ref_path);
    float *output = read_output(actual_path);
    int equal = reference && output &&
        memcmp(reference, output, (size_t)ROWS * HIDDEN * sizeof(float)) == 0;
    if (equal) for (int i = 0; i < ROWS * HIDDEN; i++)
        if (!isfinite(reference[i]) || !isfinite(output[i])) { equal = 0; break; }
    check(equal, "adjacent_output_byte_identical_to_canonical");
    check(actual.cache_ok && actual.holds_ok,
          "adjacent_cache_index_and_ownership_conserved");
    check(actual.candidates == (unsigned)expected_candidates &&
          actual.position == expected_position &&
          actual.selected_samples == (unsigned)(expected_position >= 0),
          "adjacent_first_compatible_selection_and_candidate_count");
    check(actual.pair_completed == expected_completion &&
          actual.completed_pairs == (unsigned)expected_completion &&
          actual.acquired_pairs == (unsigned)expected_acquisition,
          "adjacent_actual_participation_and_completed_acquisition");
    unsigned long long expected_attempts =
        (unsigned long long)(dry &&
            (expected_position >= 0 || !strcmp(scenario, "gated")));
    check(actual.attempts == expected_attempts &&
          actual.refused == (unsigned long long)expected_refusal &&
          actual.prep_refusals == (unsigned long long)expected_refusal,
          "adjacent_single_attempt_without_later_retry");
    if (expected_position >= 0) {
        check(actual.width0 == s.widths[expected_position] &&
              actual.width1 == s.widths[expected_position + 1],
              "adjacent_selected_asymmetric_widths_preserved");
        check(actual.before == (unsigned)expected_position &&
              actual.after == (unsigned)(expected_completion ?
                  s.groups - expected_position - 2 : 0),
              "adjacent_canonical_groups_bracket_selected_position");
    }
    if (expected_acquisition) {
        check(actual.prep_misses == 2 && actual.prep_loads == 2 &&
              actual.prep_owned_releases == 2,
              "adjacent_absent_experts_acquired_and_released");
    }
    check(report_canonical_order_ok(&s, &actual, expected_completion),
          "adjacent_exact_canonical_accumulation_order");
    if (refusal_kind == C31_REF_SLOT_ALLOC)
        check(actual.prep_misses == 1 && actual.prep_loads == 0,
              "adjacent_late_slot_allocation_refusal");
    else if (refusal_kind == C31_REF_SCRATCH_OOM)
        check(actual.prep_loads == 2 && actual.prep_owned_releases == 2,
              "adjacent_late_scratch_refusal");
    else if (refusal_kind == C31_REF_HELPER_CREATE)
        check(actual.prep_loads == 2 && actual.prep_owned_releases == 2,
              "adjacent_late_helper_refusal");
    free(reference); free(output);
    unlink(ref_path); unlink(ref_report); unlink(actual_path);
    unlink(actual_report); rmdir(tmp);
}
static void test_adjacent_policy_qualification(const char *self) {
    qualify_adjacent_case(self, "prefix", "adjacent", 1, 1, 0, 8, 1, 1, 0, -1);
    qualify_adjacent_case(self, "later", "adjacent", 1, 1, 1, 7, 1, 1, 0, -1);
    qualify_adjacent_case(self, "asymmetric", "adjacent", 1, 1, 0, 8, 1, 1, 0, -1);
    qualify_adjacent_case(self, "later-slot", "adjacent", 1, 1, 1, 7, 0, 0, 1, C31_REF_SLOT_ALLOC);
    qualify_adjacent_case(self, "later-scratch", "adjacent", 1, 1, 1, 7, 0, 0, 1, C31_REF_SCRATCH_OOM);
    qualify_adjacent_case(self, "later-helper", "adjacent", 1, 1, 1, 7, 0, 0, 1, C31_REF_HELPER_CREATE);
    qualify_adjacent_case(self, "nonconsecutive", "adjacent", 1, 1, -1, 0, 0, 0, 0, -1);
    qualify_adjacent_case(self, "none", "adjacent", 1, 1, -1, 0, 0, 0, 0, -1);
    qualify_adjacent_case(self, "unsupported", "adjacent", 1, 1, -1, 0, 0, 0, 0, -1);
    qualify_adjacent_case(self, "gated", "adjacent", 1, 0, -1, 0, 1, 0, 0, -1);
    qualify_adjacent_case(self, "gated", "adjacent", 0, 1, -1, 0, 0, 0, 0, -1);
    qualify_adjacent_case(self, "invalid-policy", "typo", 1, 1, -1, 0, 0, 0, 0, -1);
    qualify_adjacent_case(self, "later-postfail", "adjacent", 1, 1, 1, 7, 0, 0, 0, -1);
}
static void test_f02_independent_arm_qualification(const char *self) {
    char tmp[512];
    const char *base = getenv("TMPDIR");
    snprintf(tmp, sizeof tmp, "%s/c31-03c-r1-arms-XXXXXX", base && *base ? base : "/tmp");
    if (!mkdtemp(tmp)) { check(0, "f02_arm_tmpdir"); return; }
    const char *arms[4] = {"A", "A2", "B", "C"};
    int dry[4] = {0, 0, 1, 1}, acq[4] = {0, 0, 0, 1};
    int ex[4];
    char paths[4][600], rpts[4][600];
    for (int i = 0; i < 4; i++) {
        snprintf(paths[i], sizeof paths[i], "%s/%s.out", tmp, arms[i]);
        snprintf(rpts[i], sizeof rpts[i], "%s/%s.out.report", tmp, arms[i]);
        ex[i] = spawn_arm(self, arms[i], paths[i], dry[i], acq[i]);
    }
    ArmReport r[4];
    for (int i = 0; i < 4; i++) parse_report(rpts[i], &r[i]);
    float *o[4];
    for (int i = 0; i < 4; i++) o[i] = read_output(paths[i]);
    int all_exit0 = ex[0] == 0 && ex[1] == 0 && ex[2] == 0 && ex[3] == 0;
    check(all_exit0, "f02_four_independent_processes_exit_zero");
    check(r[0].dry == 0 && r[0].acquire == 0 && r[0].pair_completed == 0,
          "f02_arm_A_canonical_no_cooperative_execution");
    check(r[1].dry == 0 && r[1].acquire == 0 && r[1].pair_completed == 0,
          "f02_arm_A2_canonical_matched_cache_state");
    check(r[2].dry == 1 && r[2].acquire == 0 &&
          positive_participation_gate(r[2].pair_completed,
              memcmp(o[2], o[0], (size_t)12 * HIDDEN * sizeof(float)) == 0) &&
          r[2].completed_pairs == 1 && r[2].order_ok == 1 && r[2].cache_ok == 1,
          "f02_arm_B_resident_only_positive_participation_byte_identical");
    check(r[3].dry == 1 && r[3].acquire == 1 &&
          positive_participation_gate(r[3].pair_completed,
              memcmp(o[3], o[1], (size_t)12 * HIDDEN * sizeof(float)) == 0) &&
          r[3].completed_pairs == 1 && r[3].order_ok == 1 && r[3].cache_ok == 1,
          "f02_arm_C_acquisition_enabled_positive_participation_byte_identical");
    check(memcmp(o[0], o[1], (size_t)12 * HIDDEN * sizeof(float)) == 0 &&
          memcmp(o[0], o[2], (size_t)12 * HIDDEN * sizeof(float)) == 0 &&
          memcmp(o[0], o[3], (size_t)12 * HIDDEN * sizeof(float)) == 0,
          "f02_all_arms_byte_identical");
    check(r[3].prep_misses == 2 && r[3].prep_loads == 2 &&
          r[3].prep_hits == 0 && r[3].prep_ehit_marks == 2 &&
          r[3].prep_owned_releases == 2 && r[3].canonical_after_pair_groups == 7 &&
          r[3].t_disk_nonzero == 1 && r[3].hits == 7,
          "f02_arm_C_acquisition_accounting_and_continuation");
    /* Negative control: zero completed pairs must fail even when outputs match */
    check(positive_participation_gate(0, 1) == 0,
          "f02_positive_participation_gate_rejects_zero_pairs");
    for (int i = 0; i < 4; i++) {
        free(o[i]);
        unlink(paths[i]); unlink(rpts[i]);
    }
    rmdir(tmp);
}
/* Negative-control child: canonical output under matched cache state with
 * zero cooperative execution must be rejected by the participation gate. */
static int negative_missing_execution(const char *self, const char *out_path) {
    char bad[600]; snprintf(bad, sizeof bad, "%s.bad", out_path);
    int ex = spawn_arm(self, "C", bad, 0, 0);   /* env disables experimental path */
    if (ex != 0) return 2;
    char rpt[600]; snprintf(rpt, sizeof rpt, "%s.bad.report", bad);
    ArmReport r; parse_report(rpt, &r);
    float *o = read_output(out_path), *b = read_output(bad);
    int identical = memcmp(o, b, (size_t)12 * HIDDEN * sizeof(float)) == 0;
    free(o); free(b); unlink(bad); unlink(rpt);
    /* Expected: gate rejects (exit 3), proving missing execution is detected. */
    if (identical && r.pair_completed == 0 && positive_participation_gate(r.pair_completed, identical) == 0)
        return 3;
    return 0;
}
static void test_f02_negative_missing_execution(const char *self) {
    char tmp[512];
    const char *base = getenv("TMPDIR");
    snprintf(tmp, sizeof tmp, "%s/c31-03c-r1-neg-XXXXXX", base && *base ? base : "/tmp");
    if (!mkdtemp(tmp)) { check(0, "f02_negative_tmpdir"); return; }
    char ref[600]; snprintf(ref, sizeof ref, "%s/ref.out", tmp);
    int ex = spawn_arm(self, "C", ref, 1, 1);
    int neg = negative_missing_execution(self, ref);
    check(ex == 0 && neg == 3, "f02_negative_control_detects_missing_execution");
    unlink(ref);
    char rpt[600]; snprintf(rpt, sizeof rpt, "%s.ref.out.report", tmp);
    unlink(rpt);
    rmdir(tmp);
}
/* ---------------- main ------------------------ */
int main(int argc, char **argv) {
    omp_set_dynamic(0);
    omp_set_num_threads(6);
    setenv("COLI_C31_DIAG", "1", 1);   /* enable per-preparation diagnostics */
    if (fixture_container_init()) {
        fprintf(stderr, "failed to create synthetic container location\n"); return 2;
    }
    if (!fixture_container_already_present() &&
        write_synthetic_container(g_container_path, EXPERTS, HIDDEN, INTER)) {
        fprintf(stderr, "failed to write synthetic container\n"); return 2;
    }
    if (argc >= 4 && !strcmp(argv[1], "--adjacent-arm"))
        return run_adjacent_arm(argv[2], argv[3]);
    if (argc >= 3 && !strcmp(argv[1], "--arm")) return run_arm(argv[2], argv[3]);
    if (argc >= 4 && !strcmp(argv[1], "--negative-missing")) return negative_missing_execution(argv[2], argv[3]);
    if (argc == 2 && !strcmp(argv[1], "--second-allocation-control")) {
        test_second_allocation_controls();
        printf("{\"kind\":\"summary\",\"failures\":%d,\"skipped\":%d}\n", failures, skipped);
        fixture_container_cleanup();
        return failures ? 1 : 0;
    }
    const char *zc_env = getenv("Q36_GQ_ZC");
    printf("{\"kind\":\"c31_acquire_r1_qualification\",\"baseline\":\"17ed7f1b\",\"zc_env\":\"%s\"}\n",
           zc_env ? zc_env : "default");
    test_f01_ownership_matrix();
    test_f01_rollback_sentinels();
    test_f01_negative_leak_detector();
    test_f03_queued_pair_refusal();
    test_f03_loading_slot_refusal();
    test_f03_pilot_during_experimental_reservation();
    test_f04_busy_and_representation();
    test_f05_accounting();
    test_f06_allocation_and_rollback();
    test_f07_runtime_envelope_refusal();
    test_f02_live_gate();
    test_f02_independent_arm_qualification(argv[0]);
    test_adjacent_policy_qualification(argv[0]);
    test_second_allocation_controls();
    test_f02_negative_missing_execution(argv[0]);
    printf("{\"kind\":\"summary\",\"failures\":%d,\"skipped\":%d}\n", failures, skipped);
    return failures ? 1 : 0;
}
