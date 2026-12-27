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
/* C31-03C-R1 independent baseline reproduction of F01 and F02.
 * Compiled verbatim against authorized baseline 17ed7f1b. */
static void make_routing(int idx[24], float val[24], int *cnt, int *tok, float *wt) {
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
int main(void) {
    omp_set_dynamic(0); omp_set_num_threads(6);
    if (fixture_container_init()) { fprintf(stderr, "failed to create synthetic container location\n"); return 2; }
    if (!fixture_container_already_present() &&
        write_synthetic_container(g_container_path, EXPERTS, HIDDEN, INTER)) {
        fprintf(stderr, "failed to write synthetic container\n"); return 2;
    }
    /* F01: both experts initially absent, helper creation fails after acquisition */
    if (setup_gguf(4, NULL, 0)) { check(0, "setup_gguf_failed"); return 2; }
    int idx[24]; float val[24], wt[24]; int cnt[EXPERTS + 1], tok[24];
    make_routing(idx, val, cnt, tok, wt);
    float *x = make_x();
    float *out = calloc((size_t)12 * HIDDEN, sizeof(float));
    int n1 = cnt[4] - cnt[3], n2 = cnt[8] - cnt[7];
    Slot *s1 = NULL, *s2 = NULL;
    int e1 = -1, e2 = -1;
    {
        /* lock to read slot pointers for both absent experts after attempt */
        c31_qual_pthread_create_fail = 1;
        C31Result res = c31_acquire_pair_attempt(&M, 0, 12, HIDDEN, INTER, x, cnt, tok, wt, out, &e1, &e2);
        c31_qual_pthread_create_fail = 0;
        pthread_mutex_lock(&g_pilot_mx);
        s1 = slot_indexed(&M, 0, 3); s2 = slot_indexed(&M, 0, 7);
        pthread_mutex_unlock(&g_pilot_mx);
        printf("F01 result=%s A.busy=%d B.busy=%d published_A=%d published_B=%d\n",
               res == C31_REFUSED ? "C31_REFUSED" : res == C31_COMPLETED ? "C31_COMPLETED" : "C31_FAILED",
               s1 ? (int)__atomic_load_n(&s1->busy, __ATOMIC_ACQUIRE) : -1,
               s2 ? (int)__atomic_load_n(&s2->busy, __ATOMIC_ACQUIRE) : -1,
               s1 != NULL, s2 != NULL);
        fflush(stdout);
    }
    free(out);
    teardown_gguf();
    /* F02: same-process env mutation comparator */
    unsetenv("COLI_C31_DRY"); unsetenv("COLI_C31_ACQUIRE");
    const int all_ids[9] = { 4, 11, 13, 14, 15, 25, 28, 30, 31 };
    if (setup_gguf(9, all_ids, 9)) { check(0, "setup_gguf_failed"); return 2; }
    int idx2[12 * 8]; float val2[12 * 8];
    memset(idx2, -1, sizeof(idx2));
    for (int r = 0; r < 12; r++) {
        idx2[r * 8 + 0] = 4; val2[r * 8 + 0] = 0.3f + 0.01f * r;
        idx2[r * 8 + 1] = 11; val2[r * 8 + 1] = 0.5f + 0.01f * r;
    }
    const int more_groups[7] = { 13, 14, 15, 25, 28, 30, 31 };
    for (int r = 0; r < 12; r++) {
        int g = r % 7; idx2[r * 8 + 2] = more_groups[g]; val2[r * 8 + 2] = 0.2f + 0.01f * r;
    }
    float *ref = calloc((size_t)12 * HIDDEN, sizeof(float));
    int before = c31_qual_pair_completed;
    moe_gq_run(&M, 0, x, 12, ref, idx2, val2);
    int canon_delta = c31_qual_pair_completed - before;
    teardown_gguf();
    setenv("COLI_C31_DRY", "1", 1);
    setenv("COLI_C31_ACQUIRE", "1", 1);
    const int res_ids[2] = { 13, 14 };
    if (setup_gguf(8, res_ids, 2)) { check(0, "setup_gguf_failed"); return 2; }
    float *out3 = calloc((size_t)12 * HIDDEN, sizeof(float));
    before = c31_qual_pair_completed;
    moe_gq_run(&M, 0, x, 12, out3, idx2, val2);
    int exp_delta = c31_qual_pair_completed - before;
    printf("F02 same_process dry=%d acquire=%d canonical_pairs=%d experimental_pairs=%d pair_delta=%d byte_identical=%s\n",
           c31_dry_mode(), c31_acquire_mode(), canon_delta, exp_delta, exp_delta - canon_delta,
           memcmp(out3, ref, (size_t)12 * HIDDEN * sizeof(float)) == 0 ? "true" : "false");
    fflush(stdout);
    free(ref); free(out3); free(x);
    teardown_gguf();
    return 0;
}
