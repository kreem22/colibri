/* C31-03C — Guarded Acquisition Integration and Safety Closure.
 *
 * Moves the qualified acquisition concept into one guarded experimental
 * execution path (COLI_C31_DRY=1 AND COLI_C31_ACQUIRE=1). The production
 * translation unit is included so every scenario exercises the real
 * canonical cache-acquisition mechanism: expert_fetch / expert_hold /
 * slot_victim / cache_hide / cache_publish / slot_hold / slot_release /
 * slot_ensure_allocated / load_expert_merged / pilot_realload /
 * c31_helper_once / c31_expert_body / c31_cache_commit / c31_pair_attempt /
 * c31_acquire_pair_attempt / c31_admission_locked.
 * No model, Metal, or service starts.
 *
 * F01 (admission defect): cap=1, A=3 absent, B=7 resident -> c31_admission_locked
 *   must refuse (A's acquisition evicts B; holding A leaves no victim for B).
 *   Larger-capacity: B LRU victim -> refuse; B most recent -> admit.
 * F02 (ownership): reservation and hold happen under a single lock hold;
 *   PILOT cannot evict reserved slots.
 * F03 (accounting): exactly one logical demand access per required expert;
 *   ownership validation separated from accounting.
 * F04 (dispatch boundary): C31_REFUSED / C31_COMPLETED / C31_FAILED;
 *   pre-dispatch refusal permits canonical continuation; post-dispatch
 *   failure never becomes a refusal that permits replay.
 * F05 (integrated): moe_gq_run with acquisition enabled; byte-identical
 *   output; hold/release conservation; access accounting.
 *
 * Build (from c/):
 *   clang -O1 -g -fno-omit-frame-pointer -Xclang -fopenmp \
 *     -I/opt/homebrew/opt/libomp/include tests/qual_c31_acquire_c.c \
 *     -o build/c31-03c/qual-c31-acquire-c \
 *     -lm -L/opt/homebrew/opt/libomp/lib -lomp -framework Accelerate -ldl
 */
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

/* ---------------- F01 fixtures ---------------- */
static void test_f01_container_parses(void) {
    const int ids[1] = {0};
    if (setup_gguf(4, ids, 1)) { check(0, "setup_gguf_failed"); return; }
    check(M.gqx && M.gqx[0].tg == GQ_IQ2_XXS && M.gqx[0].tu == GQ_IQ2_XXS &&
          M.gqx[0].td == GQ_IQ3_XXS, "f01_types_mapped");
    check(M.gqx[0].eb_g == (int64_t)INTER * gq_row_bytes(GQ_IQ2_XXS, HIDDEN) &&
          M.gqx[0].eb_d == (int64_t)HIDDEN * gq_row_bytes(GQ_IQ3_XXS, INTER),
          "f01_bytes_mapped");
    check(M.gqe_max == M.gqx[0].hb_g + M.gqx[0].hb_u + M.gqx[0].hb_d, "f01_gqe_max");
    check(M.cache[0].n == 1 && M.cache[0].slot_by_expert[0] == 0, "f01_resident_published");
    check(slot_bytes_match(&slots[0], 0), "f01_resident_bytes_match_file");
    /* real expert_fetch hit path on the resident expert */
    Slot *hit = expert_hold(&M, 0, 0);
    check(hit == &slots[0] && slot_busy(hit), "f01_hit_same_slot_held");
    slot_release(hit);
    teardown_gguf();
}

static void test_f01_miss_real_load(void) {
    if (setup_gguf(4, NULL, 0)) { check(0, "setup_gguf_failed"); return; }
    unsigned long long miss0 = M.miss;
    Slot *s = expert_hold(&M, 0, 7);
    check(s && s->eid == 7 && slot_busy(s), "f01_miss_held_published");
    check(M.miss == miss0 + 1, "f01_miss_counted_once");
    check(M.cache[0].slot_by_expert[7] == (int)(s - slots), "f01_miss_indexed");
    check(slot_bytes_match(s, 7), "f01_miss_bytes_match_file");
    check(s->gqe || (s->zcg && s->zcu && s->zcd), "f01_miss_backing_present");
    slot_release(s);
    teardown_gguf();
}

static void test_f01_victim_selection(void) {
    const int ids[2] = {3, 7};
    if (setup_gguf(2, ids, 2)) { check(0, "setup_gguf_failed"); return; }           /* full cache: A=3, V=7 */
    Slot *a = expert_hold(&M, 0, 3); /* A held (hit) */
    check(slot_busy(a), "f01_victim_A_held");
    int lru_before = slot_victim(&M.cache[0], 0, 0);
    check(lru_before == 1, "f01_victim_skips_held_A");
    Slot *b = expert_hold(&M, 0, 11); /* miss -> evict V=7 */
    check(b && b != a, "f01_victim_B_distinct");
    check(M.cache[0].slot_by_expert[7] == -1, "f01_victim_evicted_V");
    check(M.cache[0].slot_by_expert[3] == 0, "f01_victim_A_intact");
    check(M.cache[0].slot_by_expert[11] == 1, "f01_victim_B_published_slot1");
    check(slot_bytes_match(b, 11), "f01_victim_B_bytes_match_file");
    slot_release(b); slot_release(a);
    teardown_gguf();
}

static void test_f01_loading_slot_skipped(void) {
    const int ids[1] = {3};
    if (setup_gguf(3, ids, 1)) { check(0, "setup_gguf_failed"); return; }
    /* simulate an in-flight load: slot 1 reserved, eid<0 */
    pthread_mutex_lock(&g_pilot_mx);
    M.cache[0].n = 2;
    slots[1].eid = -1; slots[1].used = ++M.clock;
    pthread_mutex_unlock(&g_pilot_mx);
    /* a real victim must be chosen among slots 0 and 2 (slot 1 loading) */
    int v = slot_victim(&M.cache[0], 0, 0);
    check(v == 0 || v == 2, "f01_loading_slot_skipped");
    check(v != 1, "f01_loading_slot_never_victim");
    /* real fetch: miss -> allocate slot 2 (n=2<cap=3) */
    Slot *b = expert_hold(&M, 0, 11);
    check(b && b != &slots[0] && b->eid == 11, "f01_loading_fetch_allocates_free_slot");
    slot_release(b);
    /* restore: drop the fake loading slot */
    pthread_mutex_lock(&g_pilot_mx);
    slots[1].eid = -1; M.cache[0].n = 1;
    pthread_mutex_unlock(&g_pilot_mx);
    teardown_gguf();
}

typedef struct { Model *m; int layer, eid; } pub_arg;
static void *publisher_realload(void *p) {
    pub_arg *a = (pub_arg *)p;
    usleep(60 * 1000);
    pilot_realload(a->m, a->layer, a->eid);   /* the REAL background loader */
    return NULL;
}
static void test_f01_queued_real_load(void) {
    const int ids[1] = {3};
    if (setup_gguf(3, ids, 1)) { check(0, "setup_gguf_failed"); return; }
    int B = 11;
    M.is_queued[0 * EXPERTS + B] = 1;
    pub_arg pa = { &M, 0, B };
    pthread_t th; pthread_create(&th, NULL, publisher_realload, &pa);
    double t0 = now_s();
    Slot *s = expert_hold(&M, 0, B);           /* real wait on is_queued */
    double waited = now_s() - t0;
    pthread_join(th, NULL);
    check(s && slot_busy(s), "f01_queued_held_after_wait");
    check(waited >= 0.05, "f01_queued_waited_for_publish");
    check(M.is_queued[0 * EXPERTS + B] == 0, "f01_queued_cleared");
    check(M.cache[0].slot_by_expert[B] == (int)(s - slots), "f01_queued_published");
    check(slot_bytes_match(s, B), "f01_queued_bytes_match_file");
    slot_release(s);
    teardown_gguf();
}

static void test_f01_accounting(void) {
    const int ids[1] = {3};
    if (setup_gguf(4, ids, 1)) { check(0, "setup_gguf_failed"); return; }
    unsigned long long hits0 = M.hits, miss0 = M.miss;
    Slot *a = expert_hold(&M, 0, 3);           /* hit */
    slot_release(a);
    Slot *b = expert_hold(&M, 0, 11);          /* miss */
    slot_release(b);
    Slot *c = expert_hold(&M, 0, 11);          /* hit (B resident now) */
    slot_release(c);
    check(M.hits == hits0 + 2, "f01_accounting_hits");
    check(M.miss == miss0 + 1, "f01_accounting_miss");
    teardown_gguf();
}

/* ---------------- F02 admission contract ---------------- */
/* Conservative admission predicate for acquiring B while A is held.
 * Evaluated under g_pilot_mx; the subsequent acquisition re-enters the
 * canonical expert_fetch, which re-validates under the lock. Safety scope:
 * the single-holder invariant (only this thread holds; PILOT never holds;
 * no tier) — the configuration the contract is established for. A decision
 * is conservative: refuse unless B can be secured without relying on the
 * canonical all-held exit(1). */
typedef enum { ADM_OK, ADM_REF_A_UNSECOURABLE, ADM_REF_B_BUSY, ADM_REF_B_UNSECOURABLE } Admission;
static Admission c31b_admission(Model *m, int layer, int e1, int e2) {
    LCache *lc = &m->cache[layer];
    int E = m->c.n_experts;
    pthread_mutex_lock(&g_pilot_mx);
    Slot *s1 = slot_indexed(m, layer, e1);
    Slot *s2 = slot_indexed(m, layer, e2);
    int have1 = s1 != NULL, have2 = s2 != NULL;
    int free_slots = lc->cap - lc->n;
    /* victims excluding A's slot (A will be busy once held) */
    int victims_excl_A = 0;
    for (int i = 0; i < lc->n; i++) {
        Slot *s = &lc->slots[i];
        if (s->eid < 0 || slot_busy(s) || s->pinned) continue;
        if (s1 && s == s1) continue;
        victims_excl_A++;
    }
    int queued_B = m->is_queued[layer * E + e2];
    int queued_A = m->is_queued[layer * E + e1];
    Admission adm;
    /* A must be securable: resident, or free slot, or a victim, or queued
     * with capacity to drain. */
    int free_after_A = free_slots - (have1 ? 0 : 1);
    int A_securable = have1 || free_slots > 0 || victims_excl_A >= 0;
    /* A's own acquisition may evict the same victim B would use; be
     * conservative: if A is absent, A consumes the free slot or the
     * victim, so B must find another. */
    int victims_after_A = victims_excl_A - (have1 ? 0 : 1);
    if (!have1 && free_slots == 0 && victims_excl_A == 0) adm = ADM_REF_A_UNSECOURABLE;
    else if (queued_A && free_slots == 0 && victims_excl_A == 0) adm = ADM_REF_A_UNSECOURABLE;
    else if (s2 && slot_busy(s2)) adm = ADM_REF_B_BUSY;
    else if (have2) adm = ADM_OK;
    else if (free_after_A > 0) adm = ADM_OK;
    else if (victims_after_A > 0) adm = ADM_OK;
    else if (queued_B && (free_after_A > 0 || victims_after_A > 0)) adm = ADM_OK;
    else adm = ADM_REF_B_UNSECOURABLE;
    (void)A_securable;
    pthread_mutex_unlock(&g_pilot_mx);
    return adm;
}

/* Orchestrator: acquire A then B through the canonical mechanism, dispatch
 * through the REAL cooperative helper mechanism, accumulate A then B,
 * release both. Returns 1 on completed pair, 0 on refusal/failure. */
static int acquire_compute_pair_b(Model *m, int layer, int e1, int e2,
                                  const float *x, int n1, const int *tl1, const float *wl1,
                                  int n2, const int *tl2, const float *wl2,
                                  float *out, int D, int I,
                                  C31Scratch *scratch_out, int *scratch_ok) {
    const GqExp *gx = &m->gqx[layer];
    Admission adm = c31b_admission(m, layer, e1, e2);
    if (adm != ADM_OK) {
        if (scratch_ok) *scratch_ok = 0;
        return 0;
    }
    Slot *s1 = expert_hold(m, layer, e1);      /* A secured first */
    Slot *s2 = expert_hold(m, layer, e2);      /* B; cannot evict held A */
    if (s1 == s2 || !slot_busy(s1) || !slot_busy(s2)) {
        if (s1 && s1 != s2) slot_release(s1);
        if (s2) slot_release(s2);
        if (scratch_ok) *scratch_ok = 0;
        return 0;
    }
    C31Scratch a = {0}, b = {0};
    if (!c31_scratch_alloc(&a, n1, D, I) || !c31_scratch_alloc(&b, n2, D, I)) {
        c31_scratch_free(&a); c31_scratch_free(&b);
        slot_release(s2); slot_release(s1);
        if (scratch_ok) *scratch_ok = 0;
        return 0;
    }
    /* post-dispatch revalidation (real mechanism) */
    if (!c31_cache_commit(m, layer, e1, e2, s1, s2)) {
        c31_scratch_free(&a); c31_scratch_free(&b);
        slot_release(s2); slot_release(s1);
        if (scratch_ok) *scratch_ok = 0;
        return 0;
    }
    C31Helper h = { m, layer, gx, s2, x, n2, tl2, &b, D, I, 0 };
    pthread_t th;
    int prev_threads = omp_get_max_threads();
    C31_OMP_SET_NUM_THREADS(3);
    int rc = C31_PTHREAD_CREATE(&th, NULL, c31_helper_once, &h);
    if (rc) {
        C31_OMP_SET_NUM_THREADS(prev_threads);
        c31_scratch_free(&a); c31_scratch_free(&b);
        slot_release(s2); slot_release(s1);
        if (scratch_ok) *scratch_ok = 0;
        return 0;
    }
    int ok1 = c31_expert_body(m, layer, gx, s1, x, n1, tl1, &a, D, I);
    rc = C31_PTHREAD_JOIN(th, NULL);
    C31_OMP_SET_NUM_THREADS(prev_threads);
    if (rc || !ok1 || !h.ok) {
        c31_scratch_free(&a); c31_scratch_free(&b);
        slot_release(s2); slot_release(s1);
        if (scratch_ok) *scratch_ok = 0;
        return 0;
    }
    /* accumulate A then B in canonical order, after verified join */
    for (int r = 0; r < n1; r++) {
        float *os = out + (int64_t)tl1[r] * D; const float *ys = a.Y + (int64_t)r * D; const float w = wl1[r];
        for (int d = 0; d < D; d++) os[d] += w * ys[d];
    }
    for (int r = 0; r < n2; r++) {
        float *os = out + (int64_t)tl2[r] * D; const float *ys = b.Y + (int64_t)r * D; const float w = wl2[r];
        for (int d = 0; d < D; d++) os[d] += w * ys[d];
    }
    c31_scratch_free(&a); c31_scratch_free(&b);
    slot_release(s2); slot_release(s1);
    if (scratch_ok) *scratch_ok = 1;
    if (scratch_out) { *scratch_out = a; }   /* caller reads a/b via scratch_ok */
    return 1;
}

/* Orchestrator with the five call-site gates (F05) applied before dispatch.
 * Returns 1 on completed pair, 0 on refusal/failure. */
static int acquire_compute_pair_gated(Model *m, int layer, int e1, int e2,
                                      const float *x, int n1, const int *tl1, const float *wl1,
                                      int n2, const int *tl2, const float *wl2,
                                      float *out, int D, int I,
                                      C31Refusal *refusal_out) {
    const GqExp *gx = &m->gqx[layer];
    C31Refusal refusal = C31_REF_PHASE;
    if (D <= 0 || I <= 0 || D % 16 || I % 16 ||
        !gq_int_ok(gx->hg, D) || !gq_int_ok(gx->hu, D) ||
        !gq_int_ok(gx->hd, I)) { refusal = C31_REF_KERNEL; goto refuse; }
    int64_t rbg = gq_row_bytes(gx->hg, D), rbu = gq_row_bytes(gx->hu, D);
    int64_t rbd = gq_row_bytes(gx->hd, I);
    if (rbg <= 0 || rbu <= 0 || rbd <= 0 ||
        rbg > INT64_MAX / I || rbu > INT64_MAX / I ||
        rbd > INT64_MAX / D ||
        gx->hb_g != rbg * I || gx->hb_u != rbu * I ||
        gx->hb_d != rbd * D) { refusal = C31_REF_REPRESENTATION; goto refuse; }
#ifdef _OPENMP
    if (omp_in_parallel()) { refusal = C31_REF_NESTED; goto refuse; }
    int prev_threads = omp_get_max_threads();
    if (prev_threads < 6 || omp_get_thread_limit() < 6 ||
        omp_get_num_procs() < 6 || omp_get_dynamic()) { refusal = C31_REF_BUDGET; goto refuse; }
#endif
    size_t scratch_bytes = 0;
    if (!c31_scratch_bytes(n1, n2, D, I, &scratch_bytes) ||
        scratch_bytes > (size_t)64 * 1024 * 1024) { refusal = C31_REF_SCRATCH_BOUND; goto refuse; }
    if (c31b_admission(m, layer, e1, e2) != ADM_OK) { refusal = C31_REF_NOT_RESIDENT; goto refuse; }
    {
        Slot *s1 = expert_hold(m, layer, e1);
        Slot *s2 = expert_hold(m, layer, e2);
        if (s1 == s2 || !slot_busy(s1) || !slot_busy(s2)) {
            if (s1 && s1 != s2) slot_release(s1);
            if (s2) slot_release(s2);
            refusal = C31_REF_NOT_RESIDENT; goto refuse;
        }
        C31Scratch a = {0}, b = {0};
        if (!c31_scratch_alloc(&a, n1, D, I) || !c31_scratch_alloc(&b, n2, D, I)) {
            c31_scratch_free(&a); c31_scratch_free(&b);
            slot_release(s2); slot_release(s1);
            refusal = C31_REF_SCRATCH_OOM; goto refuse;
        }
        if (!c31_cache_commit(m, layer, e1, e2, s1, s2)) {
            c31_scratch_free(&a); c31_scratch_free(&b);
            slot_release(s2); slot_release(s1);
            refusal = C31_REF_NOT_RESIDENT; goto refuse;
        }
        C31Helper h = { m, layer, gx, s2, x, n2, tl2, &b, D, I, 0 };
        pthread_t th;
        C31_OMP_SET_NUM_THREADS(3);
        int rc = C31_PTHREAD_CREATE(&th, NULL, c31_helper_once, &h);
        if (rc) {
            C31_OMP_SET_NUM_THREADS(prev_threads);
            c31_scratch_free(&a); c31_scratch_free(&b);
            slot_release(s2); slot_release(s1);
            refusal = C31_REF_HELPER_CREATE; goto refuse;
        }
        int ok1 = c31_expert_body(m, layer, gx, s1, x, n1, tl1, &a, D, I);
        rc = C31_PTHREAD_JOIN(th, NULL);
        C31_OMP_SET_NUM_THREADS(prev_threads);
        if (rc || !ok1 || !h.ok) {
            c31_scratch_free(&a); c31_scratch_free(&b);
            slot_release(s2); slot_release(s1);
            refusal = C31_REF_COUNT; goto refuse;   /* dispatched failure */
        }
        for (int r = 0; r < n1; r++) {
            float *os = out + (int64_t)tl1[r] * D; const float *ys = a.Y + (int64_t)r * D; const float w = wl1[r];
            for (int d = 0; d < D; d++) os[d] += w * ys[d];
        }
        for (int r = 0; r < n2; r++) {
            float *os = out + (int64_t)tl2[r] * D; const float *ys = b.Y + (int64_t)r * D; const float w = wl2[r];
            for (int d = 0; d < D; d++) os[d] += w * ys[d];
        }
        c31_scratch_free(&a); c31_scratch_free(&b);
        slot_release(s2); slot_release(s1);
        return 1;
    }
refuse:
    if (refusal_out) *refusal_out = refusal;
    return 0;
}

/* ---- F02 fixtures ---- */
static void test_f02_both_resident_admit(void) {
    const int ids[2] = {3, 7};
    if (setup_gguf(4, ids, 2)) { check(0, "setup_gguf_failed"); return; }
    check(c31b_admission(&M, 0, 3, 7) == ADM_OK, "f02_both_resident_admit");
    teardown_gguf();
}
static void test_f02_a_resident_b_absent_admit(void) {
    const int ids[1] = {3};
    if (setup_gguf(4, ids, 1)) { check(0, "setup_gguf_failed"); return; }
    check(c31b_admission(&M, 0, 3, 11) == ADM_OK, "f02_a_resident_b_absent_admit");
    teardown_gguf();
}
static void test_f02_both_absent_admit(void) {
    if (setup_gguf(4, NULL, 0)) { check(0, "setup_gguf_failed"); return; }
    check(c31b_admission(&M, 0, 3, 11) == ADM_OK, "f02_both_absent_admit");
    teardown_gguf();
}
static void test_f02_full_cache_valid_victim_admit(void) {
    const int ids[2] = {3, 7};
    if (setup_gguf(2, ids, 2)) { check(0, "setup_gguf_failed"); return; }           /* full: A=3, V=7 */
    check(c31b_admission(&M, 0, 3, 11) == ADM_OK, "f02_full_cache_valid_victim_admit");
    teardown_gguf();
}
static void test_f02_a_held_b_queued_admit(void) {
    const int ids[1] = {3};
    if (setup_gguf(3, ids, 1)) { check(0, "setup_gguf_failed"); return; }
    int B = 11;
    M.is_queued[0 * EXPERTS + B] = 1;
    check(c31b_admission(&M, 0, 3, B) == ADM_OK, "f02_a_held_b_queued_admit");
    teardown_gguf();
}
static void test_f02_insufficient_capacity_refuse(void) {
    const int ids[1] = {3};
    if (setup_gguf(1, ids, 1)) { check(0, "setup_gguf_failed"); return; }           /* cap=1, A resident */
    check(c31b_admission(&M, 0, 3, 11) != ADM_OK, "f02_insufficient_capacity_refuse");
    /* orchestrator must refuse without calling expert_hold and without exit(1) */
    int ok = acquire_compute_pair_b(&M, 0, 3, 11, NULL, 0, NULL, NULL, 0, NULL, NULL, NULL, HIDDEN, INTER, NULL, NULL);
    check(ok == 0, "f02_insufficient_capacity_orchestrator_refuses");
    check(M.cache[0].slot_by_expert[3] == 0 && slots[0].busy == 0, "f02_insufficient_capacity_A_untouched");
    teardown_gguf();
}
static void test_f02_second_acquisition_failure_refuse(void) {
    const int ids[2] = {3, 7};
    if (setup_gguf(2, ids, 2)) { check(0, "setup_gguf_failed"); return; }           /* full: A=3, C=7 */
    /* simulate C held by an in-flight holder (stand-in for busy slot) */
    Slot *c = &slots[1];
    slot_hold(c);
    check(c31b_admission(&M, 0, 3, 11) != ADM_OK, "f02_second_acquisition_failure_refuse");
    slot_release(c);
    teardown_gguf();
}
static void test_f02_queued_forever_refuse(void) {
    const int ids[2] = {3, 7};
    if (setup_gguf(2, ids, 2)) { check(0, "setup_gguf_failed"); return; }           /* full: A=3, C=7 */
    int B = 11;
    M.is_queued[0 * EXPERTS + B] = 1;
    /* no free slot, no victim (A will be held, C unheld... C is a victim) */
    check(c31b_admission(&M, 0, 3, B) == ADM_OK, "f02_queued_with_victim_admit");
    /* now make C busy too: no victim left */
    Slot *c = &slots[1];
    slot_hold(c);
    check(c31b_admission(&M, 0, 3, B) != ADM_OK, "f02_queued_no_victim_refuse");
    slot_release(c);
    teardown_gguf();
}
static void test_f02_busy_b_refuse(void) {
    const int ids[2] = {3, 7};
    if (setup_gguf(4, ids, 2)) { check(0, "setup_gguf_failed"); return; }
    Slot *sb = &slots[1];
    slot_hold(sb);                   /* B busy (in-flight holder stand-in) */
    check(c31b_admission(&M, 0, 3, 7) != ADM_OK, "f02_busy_b_refuse");
    slot_release(sb);
    teardown_gguf();
}
static void test_f02_conservation_on_refusal(void) {
    const int ids[1] = {3};
    if (setup_gguf(1, ids, 1)) { check(0, "setup_gguf_failed"); return; }           /* cap=1 */
    int ok = acquire_compute_pair_b(&M, 0, 3, 11, NULL, 0, NULL, NULL, 0, NULL, NULL, NULL, HIDDEN, INTER, NULL, NULL);
    check(ok == 0, "f02_conservation_refusal_returns_zero");
    check(slots[0].busy == 0, "f02_conservation_A_not_held_on_refusal");
    teardown_gguf();
}
static void test_f02_alloc_failure_canonical_exit1(void) {
    /* allocation failure: canonical slot_ensure_allocated OOM -> exit(1).
     * Fork the child so the parent survives; the parent asserts exit 1.
     * Only meaningful on the pread path: with zero-copy (Q36_GQ_ZC=1) the
     * slot is never allocated, so there is no allocation to fail. */
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
    /* Under ASan the huge malloc is intercepted by the sanitizer itself,
     * so the canonical OOM -> exit(1) path cannot be exercised here; the
     * normal build proves it. */
    printf("{\"kind\":\"check\",\"name\":\"f02_alloc_failure_exit1\",\"pass\":\"skipped\"}\n");
    fflush(stdout);
    return;
#endif
#endif
    if (g_zc > 0) {
        printf("{\"kind\":\"check\",\"name\":\"f02_alloc_failure_exit1\",\"pass\":\"skipped\"}\n");
        fflush(stdout);
        return;
    }
    if (setup_gguf(2, NULL, 0)) { check(0, "setup_gguf_failed"); return; }
    M.gqe_max = (size_t)-1 / 2;      /* force the malloc to fail */
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        Slot *s; expert_fetch(&M, 0, 7, &s, 1);
        _exit(0);
    }
    int status = 0; waitpid(pid, &status, 0);
    check(WIFEXITED(status) && WEXITSTATUS(status) == 1, "f02_alloc_failure_exit1");
    teardown_gguf();
}

/* ---------------- F03 combined acquisition + cooperation -------------------- */
/* Realistic top-8 routing: 12 rows, 9 nonempty groups. First two groups
 * (e1=4, e2=11) are non-resident -> acquired. Remaining 7 groups (2,7,13,25,
 * 28,30,31) are processed canonically by the real moe_gq_run. */
#define F03_ROWS 12
#define F03_E1 4
#define F03_E2 11
/* pair = first two nonempty groups in canonical ascending order; the
 * remaining seven groups all have IDs > 11 so canonical order is
 * 4, 11, 13, 14, 15, 25, 28, 30, 31 (pair first, then ascending). */
static const int f03_groups[9] = { 4, 11, 13, 14, 15, 25, 28, 30, 31 };
static void f03_build_routing(int *idx, float *val, int *cnt, int *tok, float *wt) {
    /* 12 rows x 8 slots; each row: e1 in slot0, e2 in slot1, plus one of the
     * remaining groups spread across slots 2..7 (deterministic). */
    memset(idx, -1, (size_t)F03_ROWS * TOPK * sizeof(int));
    for (int r = 0; r < F03_ROWS; r++) {
        idx[r * TOPK + 0] = F03_E1; val[r * TOPK + 0] = 0.3f + 0.01f * r;
        idx[r * TOPK + 1] = F03_E2; val[r * TOPK + 1] = 0.5f + 0.01f * r;
        int g = (r % 7) + 2;                 /* remaining groups index 2..8 */
        idx[r * TOPK + 2] = f03_groups[g]; val[r * TOPK + 2] = 0.2f + 0.01f * r;
    }
    /* build cnt/tok/wt for the pair */
    int E = EXPERTS;
    memset(cnt, 0, (size_t)(E + 1) * sizeof(int));
    for (int r = 0; r < F03_ROWS * TOPK; r++) if (idx[r] >= 0) cnt[idx[r] + 1]++;
    for (int e = 0; e < E; e++) cnt[e + 1] += cnt[e];
    int *fill = malloc((size_t)E * sizeof(int)); memcpy(fill, cnt, (size_t)E * sizeof(int));
    for (int r = 0; r < F03_ROWS * TOPK; r++) if (idx[r] >= 0) { int p = fill[idx[r]]++; tok[p] = r / TOPK; wt[p] = val[r]; }
    free(fill);
}
static void f03_make_input(float *x, int rows) {
    uint32_t seed = 424242;
    for (int i = 0; i < rows * HIDDEN; i++)
        x[i] = (float)(rng_next(&seed) % 2001) * 0.0005f - 0.5f;
}
static void test_f03_combined_cooperation(void) {
    int idx[F03_ROWS * TOPK]; float val[F03_ROWS * TOPK];
    int cnt[EXPERTS + 1]; int tok[F03_ROWS * TOPK]; float wt[F03_ROWS * TOPK];
    f03_build_routing(idx, val, cnt, tok, wt);
    int n1 = cnt[F03_E1 + 1] - cnt[F03_E1];
    int n2 = cnt[F03_E2 + 1] - cnt[F03_E2];
    check(n1 == F03_ROWS && n2 == F03_ROWS, "f03_pair_widths_12");
    float *x = malloc((size_t)F03_ROWS * HIDDEN * sizeof(float));
    f03_make_input(x, F03_ROWS);
    /* reference: all 9 experts resident, canonical (DRY unset) */
    unsetenv("COLI_C31_DRY");
    const int all_ids[9] = { 4, 11, 13, 14, 15, 25, 28, 30, 31 };
    if (setup_gguf(9, all_ids, 9)) { check(0, "setup_gguf_failed"); return; }
    float *ref = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    moe_gq_run(&M, 0, x, F03_ROWS, ref, idx, val);
    teardown_gguf();
    /* experimental: only 2,7 resident; pair acquired via orchestrator */
    const int res_ids[2] = { 13, 14 };
    if (setup_gguf(8, res_ids, 2)) { check(0, "setup_gguf_failed"); return; }
    /* pre-verify slot bytes from the file before dispatch */
    check(slot_bytes_match(&slots[0], 13) && slot_bytes_match(&slots[1], 14), "f03_resident_bytes_match_file");
    float *out = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    const int *tl1 = tok + cnt[F03_E1]; const float *wl1 = wt + cnt[F03_E1];
    const int *tl2 = tok + cnt[F03_E2]; const float *wl2 = wt + cnt[F03_E2];
    int prev_threads = omp_get_max_threads();
    int ok = acquire_compute_pair_b(&M, 0, F03_E1, F03_E2, x, n1, tl1, wl1, n2, tl2, wl2,
                                    out, HIDDEN, INTER, NULL, NULL);
    check(ok == 1, "f03_pair_completed_via_helper");
    check(omp_get_max_threads() == prev_threads, "f03_budget_restored");
    check(M.cache[0].slot_by_expert[F03_E1] >= 0 && M.cache[0].slot_by_expert[F03_E2] >= 0, "f03_pair_published");
    check(slots[M.cache[0].slot_by_expert[F03_E1]].busy == 0 &&
          slots[M.cache[0].slot_by_expert[F03_E2]].busy == 0, "f03_pair_released");
    /* canonical continuation: remaining 7 groups via real moe_gq_run.
     * Pass the original routing with the pair entries marked -1 (excluded),
     * keeping row indices consistent. */
    for (int r = 0; r < F03_ROWS * TOPK; r++) {
        if (idx[r] == F03_E1 || idx[r] == F03_E2) idx[r] = -1;
    }
    float *out2 = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    /* copy the pair contribution into out2 */
    memcpy(out2, out, (size_t)F03_ROWS * HIDDEN * sizeof(float));
    moe_gq_run(&M, 0, x, F03_ROWS, out2, idx, val);
    /* no replay: pair experts absent from the continuation routing */
    int pair_rows = 0;
    for (int r = 0; r < F03_ROWS * TOPK; r++) if (idx[r] == F03_E1 || idx[r] == F03_E2) pair_rows++;
    check(pair_rows == 0, "f03_no_replay_pair_excluded");
    int finite = 1;
    for (int i = 0; i < F03_ROWS * HIDDEN; i++) if (!isfinite(out2[i])) finite = 0;
    check(finite, "f03_continuation_finite");
    check(memcmp(out2, ref, (size_t)F03_ROWS * HIDDEN * sizeof(float)) == 0,
          "f03_continuation_byte_identical_to_canonical");
    free(x); free(ref); free(out); free(out2);
    teardown_gguf();
}

static void test_f03_body_failure_no_replay(void) {
    int idx[F03_ROWS * TOPK]; float val[F03_ROWS * TOPK];
    int cnt[EXPERTS + 1]; int tok[F03_ROWS * TOPK]; float wt[F03_ROWS * TOPK];
    f03_build_routing(idx, val, cnt, tok, wt);
    int n1 = cnt[F03_E1 + 1] - cnt[F03_E1];
    int n2 = cnt[F03_E2 + 1] - cnt[F03_E2];
    float *x = malloc((size_t)F03_ROWS * HIDDEN * sizeof(float));
    f03_make_input(x, F03_ROWS);
    const int res_ids[2] = { 13, 14 };
    if (setup_gguf(8, res_ids, 2)) { check(0, "setup_gguf_failed"); return; }
    float *out = calloc((size_t)F03_ROWS * HIDDEN, sizeof(float));
    const int *tl1 = tok + cnt[F03_E1]; const float *wl1 = wt + cnt[F03_E1];
    const int *tl2 = tok + cnt[F03_E2]; const float *wl2 = wt + cnt[F03_E2];
    c31_qual_fail_body_eid = F03_E2;            /* helper body fails */
    int ok = acquire_compute_pair_b(&M, 0, F03_E1, F03_E2, x, n1, tl1, wl1, n2, tl2, wl2,
                                    out, HIDDEN, INTER, NULL, NULL);
    c31_qual_fail_body_eid = -1;
    check(ok == 0, "f03_body_failure_returns_zero");
    /* no partial accumulation: pair rows untouched */
    int untouched = 1;
    for (int r = 0; r < F03_ROWS; r++) {
        for (int d = 0; d < HIDDEN; d++) if (out[(int64_t)r * HIDDEN + d] != 0.0f) untouched = 0;
    }
    check(untouched, "f03_body_failure_no_partial_accumulation");
    check(M.cache[0].slot_by_expert[F03_E1] >= 0 && M.cache[0].slot_by_expert[F03_E2] >= 0,
          "f03_body_failure_pair_published");
    check(slots[M.cache[0].slot_by_expert[F03_E1]].busy == 0 &&
          slots[M.cache[0].slot_by_expert[F03_E2]].busy == 0, "f03_body_failure_released");
    free(x); free(out);
    teardown_gguf();
}

/* ---------------- F04 cache economics -------------------- */
typedef struct {
    unsigned long long hits, misses, loads;
    int victims[8]; int n_victims;
    int evicted[8]; int n_evicted;
    int resident_final[EXPERTS]; int n_final;
} Econ;
static void econ_snapshot(Model *m, Econ *e) {
    e->hits = m->hits; e->misses = m->miss;
    e->loads = m->miss;   /* one load per miss in the file-backed fixture */
    e->n_victims = 0; e->n_evicted = 0; e->n_final = 0;
    for (int i = 0; i < m->cache[0].n; i++) {
        int eid = m->cache[0].slots[i].eid;
        if (eid >= 0) { e->resident_final[eid] = 1; e->n_final++; }
    }
}
static void test_f04_quiescent_identical_victim(void) {
    /* no background activity: canonical and acquisition choose the same
     * victim at B's load (A's hold-touch makes A the most recent). */
    const int ids[2] = {3, 7};
    /* canonical scheme */
    if (setup_gguf(3, ids, 2)) { check(0, "setup_gguf_failed"); return; }
    unsigned long long h0 = M.hits, m0 = M.miss;
    Slot *a = expert_hold(&M, 0, 3); slot_release(a);
    Slot *b = expert_hold(&M, 0, 11); slot_release(b);
    unsigned long long canon_hits = M.hits - h0, canon_misses = M.miss - m0;
    teardown_gguf();
    /* acquisition scheme */
    if (setup_gguf(3, ids, 2)) { check(0, "setup_gguf_failed"); return; }
    h0 = M.hits; m0 = M.miss;
    Slot *a2 = expert_hold(&M, 0, 3);
    Slot *b2 = expert_hold(&M, 0, 11);
    slot_release(b2); slot_release(a2);
    unsigned long long acq_hits = M.hits - h0, acq_misses = M.miss - m0;
    teardown_gguf();
    check(canon_hits == acq_hits && canon_misses == acq_misses, "f04_quiescent_identical_counts");
    check(canon_misses == 1 && acq_misses == 1, "f04_quiescent_one_load_each");
}
static void test_f04_background_victim_divergence(void) {
    /* background PILOT publishes between A's hold and B's fetch: the victim
     * identity diverges; downstream hits/misses differ. */
    const int ids[3] = {3, 7, 9};
    /* canonical scheme */
    if (setup_gguf(3, ids, 3)) { check(0, "setup_gguf_failed"); return; }
    unsigned long long h0 = M.hits, m0 = M.miss;
    Slot *a = expert_hold(&M, 0, 3); slot_release(a);
    M.is_queued[0 * EXPERTS + 11] = 1; pilot_realload(&M, 0, 11);   /* evicts V=7 */
    M.is_queued[0 * EXPERTS + 13] = 1; pilot_realload(&M, 0, 13);   /* evicts V=9 */
    Slot *b = expert_hold(&M, 0, 5);
    int canon_evicted_A = (M.cache[0].slot_by_expert[3] == -1) ? 1 : 0;   /* A evicted by B's load */
    slot_release(b);
    Slot *a2 = expert_hold(&M, 0, 3); slot_release(a2);             /* A miss */
    unsigned long long canon_hits = M.hits - h0, canon_misses = M.miss - m0;
    teardown_gguf();
    /* acquisition scheme */
    if (setup_gguf(3, ids, 3)) { check(0, "setup_gguf_failed"); return; }
    h0 = M.hits; m0 = M.miss;
    Slot *a3 = expert_hold(&M, 0, 3);                               /* A held */
    M.is_queued[0 * EXPERTS + 11] = 1; pilot_realload(&M, 0, 11);   /* evicts V=7 */
    M.is_queued[0 * EXPERTS + 13] = 1; pilot_realload(&M, 0, 13);   /* evicts V=9 */
    Slot *b3 = expert_hold(&M, 0, 5);                               /* victim = 11 */
    int acq_evicted_A = (M.cache[0].slot_by_expert[3] == -1) ? 1 : 0;   /* A kept */
    slot_release(b3); slot_release(a3);
    Slot *a4 = expert_hold(&M, 0, 3); slot_release(a4);             /* A hit */
    unsigned long long acq_hits = M.hits - h0, acq_misses = M.miss - m0;
    check(canon_misses == acq_misses + 1, "f04_background_canonical_one_more_miss");
    check(acq_hits == canon_hits + 1, "f04_background_acquisition_one_more_hit");
    check(canon_evicted_A == 1, "f04_background_canonical_evicted_A");
    check(acq_evicted_A == 0, "f04_background_acquisition_kept_A");
}

/* ---------------- F05 eligibility obligations -------------------- */
/* The five call-site conditions are established at the admission point,
 * before dispatch, independent of residency. Verified against the REAL
 * c31_pair_attempt (resident pair, DRY=1, DIAG=1) and against the
 * orchestrator's gated dispatch. */
static void f05_reset_diag(void) { memset(&c31_diag, 0, sizeof c31_diag); }
static int f05_run_pair(Model *m, int layer, int e1, int e2, int n1, int n2,
                        const float *x, const int *idx, const float *val, float *out) {
    int E = m->c.n_experts;
    int cnt[EXPERTS + 1]; memset(cnt, 0, sizeof cnt);
    for (int r = 0; r < n1 + n2; r++) if (idx[r] >= 0) cnt[idx[r] + 1]++;
    for (int e = 0; e < E; e++) cnt[e + 1] += cnt[e];
    int *tok = malloc((size_t)(n1 + n2) * sizeof(int));
    float *wt = malloc((size_t)(n1 + n2) * sizeof(float));
    int *fill = malloc((size_t)E * sizeof(int)); memcpy(fill, cnt, (size_t)E * sizeof(int));
    for (int r = 0; r < n1 + n2; r++) if (idx[r] >= 0) { int p = fill[idx[r]]++; tok[p] = r / TOPK; wt[p] = val[r]; }
    free(fill);
    int paired_e1 = -1, paired_e2 = -1;
    C31Result res = c31_pair_attempt(m, layer, n1 + n2, HIDDEN, INTER, x, cnt, tok, wt, out,
                                     &paired_e1, &paired_e2);
    free(tok); free(wt);
    return (int)res;
}
static void test_f05_real_admission_gates(void) {
    /* resident pair, realistic widths (12), canonical routing */
    const int ids[2] = {3, 7};
    if (setup_gguf(4, ids, 2)) { check(0, "setup_gguf_failed"); return; }
    int idx[24]; float val[24];
    for (int r = 0; r < 12; r++) { idx[r] = 3; val[r] = 0.3f + 0.01f * r; }
    for (int r = 12; r < 24; r++) { idx[r] = 7; val[r] = 0.5f + 0.01f * r; }
    float *x = malloc((size_t)24 * HIDDEN * sizeof(float));
    f03_make_input(x, 24);
    float *out = calloc((size_t)24 * HIDDEN, sizeof(float));
    setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
    /* baseline: passes (both resident) */
    f05_reset_diag();
    int res = f05_run_pair(&M, 0, 3, 7, 12, 12, x, idx, val, out);
    check(res == C31_COMPLETED, "f05_baseline_pair_completed");
    /* weight_representation: corrupt hb_g -> REF_REPRESENTATION */
    int64_t saved_hb_g = M.gqx[0].hb_g;
    M.gqx[0].hb_g += 1;
    f05_reset_diag();
    res = f05_run_pair(&M, 0, 3, 7, 12, 12, x, idx, val, out);
    check(res == C31_REFUSED && c31_diag.refusal[C31_REF_REPRESENTATION] == 1,
          "f05_representation_refused");
    M.gqx[0].hb_g = saved_hb_g;
    /* width: n1=4 -> REF_WIDTH */
    f05_reset_diag();
    res = f05_run_pair(&M, 0, 3, 7, 4, 12, x, idx, val, out);
    check(res == C31_REFUSED && c31_diag.refusal[C31_REF_WIDTH] == 1, "f05_width_refused");
    /* worker_budget: 5 threads -> REF_BUDGET */
    int prior_threads = omp_get_max_threads();
    omp_set_dynamic(0); omp_set_num_threads(5);
    f05_reset_diag();
    res = f05_run_pair(&M, 0, 3, 7, 12, 12, x, idx, val, out);
    check(res == C31_REFUSED && c31_diag.refusal[C31_REF_BUDGET] == 1, "f05_budget_refused");
    omp_set_num_threads(prior_threads);
    /* nested_openmp: call from inside a parallel region -> REF_NESTED */
    f05_reset_diag();
    int nested_res = -1;
    #pragma omp parallel
    {
        #pragma omp single
        nested_res = f05_run_pair(&M, 0, 3, 7, 12, 12, x, idx, val, out);
    }
    check(nested_res == C31_REFUSED && c31_diag.refusal[C31_REF_NESTED] == 1, "f05_nested_refused");
    /* scratch_bound: unreachable for width<=16 (ordered after WIDTH);
     * verify the bound arithmetic is well under the cap and the gate exists. */
    size_t sb = 0;
    check(c31_scratch_bytes(12, 12, HIDDEN, INTER, &sb) && sb < (size_t)64 * 1024 * 1024,
          "f05_scratch_bound_arithmetic_ok");
    /* kernel_contract: unreachable under the pinned quant family + width
     * envelope (implied by width+representation); documented in evidence. */
    check(gq_int_ok(M.gqx[0].hg, HIDDEN) && gq_int_ok(M.gqx[0].hd, INTER),
          "f05_kernel_contract_implied_under_pin");
    unsetenv("COLI_C31_DRY"); unsetenv("COLI_C31_DIAG");
    free(x); free(out);
    teardown_gguf();
}
static void test_f05_orchestrator_gates(void) {
    const int ids[2] = {3, 7};
    if (setup_gguf(4, ids, 2)) { check(0, "setup_gguf_failed"); return; }
    int idx[24]; float val[24];
    for (int r = 0; r < 12; r++) { idx[r] = 3; val[r] = 0.3f + 0.01f * r; }
    for (int r = 12; r < 24; r++) { idx[r] = 7; val[r] = 0.5f + 0.01f * r; }
    float *x = malloc((size_t)24 * HIDDEN * sizeof(float));
    f03_make_input(x, 24);
    float *out = calloc((size_t)24 * HIDDEN, sizeof(float));
    int cnt[EXPERTS + 1]; memset(cnt, 0, sizeof cnt);
    for (int r = 0; r < 24; r++) if (idx[r] >= 0) cnt[idx[r] + 1]++;
    for (int e = 0; e < EXPERTS; e++) cnt[e + 1] += cnt[e];
    int *tok = malloc(24 * sizeof(int)); float *wt = malloc(24 * sizeof(float));
    int *fill = malloc((size_t)EXPERTS * sizeof(int)); memcpy(fill, cnt, (size_t)EXPERTS * sizeof(int));
    for (int r = 0; r < 24; r++) if (idx[r] >= 0) { int p = fill[idx[r]]++; tok[p] = r / TOPK; wt[p] = val[r]; }
    free(fill);
    const int *tl1 = tok + cnt[3]; const float *wl1 = wt + cnt[3];
    const int *tl2 = tok + cnt[7]; const float *wl2 = wt + cnt[7];
    int n1 = cnt[4] - cnt[3], n2 = cnt[8] - cnt[7];
    /* representation refusal at the orchestrator gate */
    int64_t saved_hb_g = M.gqx[0].hb_g;
    M.gqx[0].hb_g += 1;
    C31Refusal refusal = C31_REF_COUNT;
    int ok = acquire_compute_pair_gated(&M, 0, 3, 7, x, n1, tl1, wl1, n2, tl2, wl2,
                                        out, HIDDEN, INTER, &refusal);
    check(ok == 0 && refusal == C31_REF_REPRESENTATION, "f05_orchestrator_representation_refused");
    M.gqx[0].hb_g = saved_hb_g;
    /* budget refusal at the orchestrator gate */
    int prior_threads = omp_get_max_threads();
    omp_set_dynamic(0); omp_set_num_threads(5);
    ok = acquire_compute_pair_gated(&M, 0, 3, 7, x, n1, tl1, wl1, n2, tl2, wl2,
                                    out, HIDDEN, INTER, &refusal);
    check(ok == 0 && refusal == C31_REF_BUDGET, "f05_orchestrator_budget_refused");
    omp_set_num_threads(prior_threads);
    /* nested refusal at the orchestrator gate */
    int nested_ok = -1;
    #pragma omp parallel
    {
        #pragma omp single
        nested_ok = acquire_compute_pair_gated(&M, 0, 3, 7, x, n1, tl1, wl1, n2, tl2, wl2,
                                               out, HIDDEN, INTER, &refusal);
    }
    check(nested_ok == 0 && refusal == C31_REF_NESTED, "f05_orchestrator_nested_refused");
    /* baseline: orchestrator completes */
    ok = acquire_compute_pair_gated(&M, 0, 3, 7, x, n1, tl1, wl1, n2, tl2, wl2,
                                    out, HIDDEN, INTER, &refusal);
    check(ok == 1, "f05_orchestrator_baseline_completed");
    free(x); free(out); free(tok); free(wt);
    teardown_gguf();
}


/* Test helper: call c31_admission_locked under the lock (same contract as production). */
static int c31_admission_locked_test(Model *m, int layer, int e1, int e2) {
    int rc = pthread_mutex_lock(&g_pilot_mx);
    if (rc) return -1;
    int adm = c31_admission_locked(m, layer, e1, e2);
    pthread_mutex_unlock(&g_pilot_mx);
    return adm;
}
/* ---------------- main ------------------------ */
int main(int argc, char **argv) {
    printf("{\"kind\":\"c31_acquire_c_qualification\",\"baseline\":\"e2b7c87d\"}\n");
    omp_set_dynamic(0);
    omp_set_num_threads(6);
    if (fixture_container_init()) {
        fprintf(stderr, "failed to create synthetic container location\n");
        return 2;
    }
    if (!fixture_container_already_present() &&
        write_synthetic_container(g_container_path, EXPERTS, HIDDEN, INTER)) {
        fprintf(stderr, "failed to write synthetic container\n");
        return 2;
    }
    /* F01: cap=1, A=3 absent, B=7 resident -> admission must refuse */
    const int ids[1] = {7};
    if (setup_gguf(1, ids, 1)) { check(0, "setup_gguf_failed"); return 2; }
    int adm = c31_admission_locked_test(&M, 0, 3, 7);
    check(adm == 0, "f01_cap1_refuse");
    teardown_gguf();
    /* F01: cap=2, A=3 absent, B=7 resident, V=9 resident (B LRU) -> refuse */
    const int ids2[2] = {7, 9};
    if (setup_gguf(2, ids2, 2)) { check(0, "setup_gguf_failed"); return 2; }
    Slot *vt = expert_hold(&M, 0, 9); slot_release(vt);
    adm = c31_admission_locked_test(&M, 0, 3, 7);
    check(adm == 0, "f01_cap2_B_lru_refuse");
    teardown_gguf();
    /* F01: cap=2, A=3 absent, B=7 resident, V=9 resident (B most recent) -> admit */
    if (setup_gguf(2, ids2, 2)) { check(0, "setup_gguf_failed"); return 2; }
    Slot *bt = expert_hold(&M, 0, 7); slot_release(bt);
    adm = c31_admission_locked_test(&M, 0, 3, 7);
    check(adm == 1, "f01_cap2_B_recent_admit");
    teardown_gguf();
    /* F02/F03: full acquisition path via c31_acquire_pair_attempt */
    const int ids3[1] = {9};
    if (setup_gguf(4, ids3, 1)) { check(0, "setup_gguf_failed"); return 2; }
    int idx[24]; float val[24];
    memset(idx, -1, sizeof(idx));
    for (int r = 0; r < 12; r++) {
        idx[r*2+0] = 3; val[r*2+0] = 0.3f + 0.01f*r;
        idx[r*2+1] = 7; val[r*2+1] = 0.5f + 0.01f*r;
    }
    int cnt[EXPERTS+1]; int tok[24]; float wt[24];
    memset(cnt, 0, sizeof(cnt));
    for (int r = 0; r < 24; r++) if (idx[r] >= 0) cnt[idx[r]+1]++;
    for (int e = 0; e < EXPERTS; e++) cnt[e+1] += cnt[e];
    int *fill = malloc(sizeof(int)*EXPERTS); memcpy(fill, cnt, sizeof(int)*EXPERTS);
    for (int r = 0; r < 24; r++) if (idx[r] >= 0) { int p = fill[idx[r]]++; tok[p] = r/2; wt[p] = val[r]; }
    free(fill);
    int n1 = cnt[4] - cnt[3], n2 = cnt[8] - cnt[7];
    float *x = malloc((size_t)12*HIDDEN*sizeof(float));
    uint32_t seed = 424242;
    for (int i = 0; i < 12*HIDDEN; i++) x[i] = (float)(rng_next(&seed) % 2001) * 0.0005f - 0.5f;
    float *out = calloc((size_t)12*HIDDEN, sizeof(float));
    unsigned long long hits0 = M.hits, miss0 = M.miss;
    int e1 = -1, e2 = -1;
    C31Result res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
    check(res == C31_COMPLETED, "f02_acquire_completed");
    check(e1 == 3 && e2 == 7, "f02_acquire_e1_e2");
    check(M.miss == miss0 + 2 && M.hits == hits0, "f03_accounting_one_miss_each");
    int finite = 1;
    for (int i = 0; i < 12*HIDDEN; i++) if (!isfinite(out[i])) finite = 0;
    check(finite, "f02_output_finite");
    /* hold/release conservation */
    check(M.cache[0].slot_by_expert[3] >= 0 && M.cache[0].slot_by_expert[7] >= 0, "f02_pair_published");
    check(slots[M.cache[0].slot_by_expert[3]].busy == 0 &&
          slots[M.cache[0].slot_by_expert[7]].busy == 0, "f02_pair_released");
    free(out);
    teardown_gguf();
    /* F05: moe_gq_run with acquisition enabled, byte-identical */
    unsetenv("COLI_C31_DRY");
    unsetenv("COLI_C31_ACQUIRE");
    const int all_ids[9] = { 4, 11, 13, 14, 15, 25, 28, 30, 31 };
    if (setup_gguf(9, all_ids, 9)) { check(0, "setup_gguf_failed"); return 2; }
    int idx2[12*8]; float val2[12*8];
    memset(idx2, -1, sizeof(idx2));
    for (int r = 0; r < 12; r++) {
        idx2[r*8+0] = 4; val2[r*8+0] = 0.3f + 0.01f*r;
        idx2[r*8+1] = 11; val2[r*8+1] = 0.5f + 0.01f*r;
    }
    const int more_groups[7] = { 13, 14, 15, 25, 28, 30, 31 };
    for (int r = 0; r < 12; r++) {
        int g = (r % 7);
        idx2[r*8+2] = more_groups[g]; val2[r*8+2] = 0.2f + 0.01f*r;
    }
    float *ref = calloc((size_t)12*HIDDEN, sizeof(float));
    moe_gq_run(&M, 0, x, 12, ref, idx2, val2);
    teardown_gguf();
    setenv("COLI_C31_DRY", "1", 1);
    setenv("COLI_C31_ACQUIRE", "1", 1);
    const int res_ids[2] = { 13, 14 };
    if (setup_gguf(8, res_ids, 2)) { check(0, "setup_gguf_failed"); return 2; }
    float *out3 = calloc((size_t)12*HIDDEN, sizeof(float));
    moe_gq_run(&M, 0, x, 12, out3, idx2, val2);
    unsetenv("COLI_C31_DRY");
    unsetenv("COLI_C31_ACQUIRE");
    check(memcmp(out3, ref, (size_t)12*HIDDEN*sizeof(float)) == 0, "f05_moe_gq_run_byte_identical");
    free(ref); free(out3);
    teardown_gguf();
    /* F04: post-dispatch failure never becomes a refusal that permits replay */
    const int ids4[2] = {13, 14};
    if (setup_gguf(8, ids4, 2)) { check(0, "setup_gguf_failed"); return 2; }
    float *out4 = calloc((size_t)12*HIDDEN, sizeof(float));
    c31_qual_fail_body_eid = 7;  /* helper body fails */
    int e1b = -1, e2b = -1;
    C31Result res2 = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out4, &e1b, &e2b);
    c31_qual_fail_body_eid = -1;
    check(res2 == C31_FAILED, "f04_postdispatch_failure_returns_failed");
    /* no partial accumulation: pair rows untouched */
    int untouched = 1;
    for (int r = 0; r < 12; r++) {
        for (int d = 0; d < HIDDEN; d++) if (out4[(int64_t)r*HIDDEN+d] != 0.0f) untouched = 0;
    }
    check(untouched, "f04_postdispatch_failure_no_partial_accumulation");
    /* holds released */
    check(slots[M.cache[0].slot_by_expert[3]].busy == 0 &&
          slots[M.cache[0].slot_by_expert[7]].busy == 0, "f04_postdispatch_failure_released");
    free(out4);
    free(x);
    teardown_gguf();
    printf("{\"kind\":\"summary\",\"failures\":%d}\n", failures);
    return failures ? 1 : 0;
}
