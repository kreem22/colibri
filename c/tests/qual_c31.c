/* Model-free qualification of the committed C31 grouped-MoE integration.
 * The production translation unit is included so every scenario exercises
 * moe_gq_run and its real integer kernels; no model, Metal, or service starts. */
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

static void *c31_qual_malloc(size_t n);
static void c31_qual_free(void *p);
static void *(*c31_libc_malloc)(size_t);
static void (*c31_libc_free)(void *);
static int c31_qual_track_allocations;
static int c31_qual_fail_size;
int c31_qual_fail_size_once;
static pthread_mutex_t c31_qual_alloc_lock = PTHREAD_MUTEX_INITIALIZER;
static void *c31_qual_allocations[4096];
static int c31_qual_live_allocations;
int c31_qual_pthread_create_fail;
int c31_qual_join_failure_after_real_join;
int c31_qual_fail_body_eid = -1;
int c31_qual_force_act_failure_eid = -1;
int c31_qual_pair_completed;
int c31_qual_force_observer_incomplete;
int c31_qual_reset_observer_switch;
int c31_qual_canonical_order[256];
int c31_qual_canonical_count;

#define malloc c31_qual_malloc
#define free c31_qual_free
#define QWEN36_NO_MAIN
#define COLI_C31_QUAL_TEST
#include "../qwen36.c"
#undef malloc
#undef free

#include <CommonCrypto/CommonDigest.h>

#define EXPERTS 256
#define TOPK 8
#define ROWS 12
#define HIDDEN 2048
#define INTER 512
#define MAX_ACTIVE 16
#define OUT_BYTES ((size_t)ROWS * HIDDEN * sizeof(float))

static int failures;
static int track_overflow;
static Model M;
static Slot slots[MAX_ACTIVE];
static int active_eids[MAX_ACTIVE];
static int active_count;
static float *sg, *su, *sd, *post;
static Q36PrefillTiming timing;

int c31_qual_pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                            void *(*start)(void *), void *arg) {
    if (c31_qual_pthread_create_fail) return EAGAIN;
    return pthread_create(thread, attr, start, arg);
}
int c31_qual_pthread_join(pthread_t thread, void **result) {
    int rc = pthread_join(thread, result);
    if (!rc && c31_qual_join_failure_after_real_join) return EIO;
    return rc;
}
static void *c31_qual_malloc(size_t n) {
    if (!c31_libc_malloc) c31_libc_malloc = (void *(*)(size_t))dlsym(RTLD_NEXT, "malloc");
    if (n == (size_t)c31_qual_fail_size &&
        __atomic_exchange_n(&c31_qual_fail_size_once, 0, __ATOMIC_ACQ_REL)) {
        return NULL;
    }
    void *p = c31_libc_malloc(n);
    if (p && c31_qual_track_allocations) {
        int rc = pthread_mutex_lock(&c31_qual_alloc_lock);
        if (rc) { fprintf(stderr, "allocation tracker lock failed: %d\n", rc); abort(); }
        int i;
        for (i = 0; i < (int)(sizeof c31_qual_allocations / sizeof c31_qual_allocations[0]); i++)
            if (!c31_qual_allocations[i]) break;
        if (i == (int)(sizeof c31_qual_allocations / sizeof c31_qual_allocations[0])) {
            track_overflow = 1;
        } else {
            c31_qual_allocations[i] = p;
            c31_qual_live_allocations++;
        }
        rc = pthread_mutex_unlock(&c31_qual_alloc_lock);
        if (rc) { fprintf(stderr, "allocation tracker unlock failed: %d\n", rc); abort(); }
    }
    return p;
}
static void c31_qual_free(void *p) {
    if (p && c31_qual_track_allocations) {
        int rc = pthread_mutex_lock(&c31_qual_alloc_lock);
        if (rc) { fprintf(stderr, "allocation tracker lock failed: %d\n", rc); abort(); }
        for (int i = 0; i < (int)(sizeof c31_qual_allocations / sizeof c31_qual_allocations[0]); i++) {
            if (c31_qual_allocations[i] == p) {
                c31_qual_allocations[i] = NULL;
                c31_qual_live_allocations--;
                break;
            }
        }
        rc = pthread_mutex_unlock(&c31_qual_alloc_lock);
        if (rc) { fprintf(stderr, "allocation tracker unlock failed: %d\n", rc); abort(); }
    }
    if (!c31_libc_free) c31_libc_free = (void (*)(void *))dlsym(RTLD_NEXT, "free");
    c31_libc_free(p);
}

static void check(int ok, const char *name) {
    printf("{\"kind\":\"check\",\"name\":\"%s\",\"pass\":%s}\n",
           name, ok ? "true" : "false");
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
static void setup_model(const int *eids, int groups, int postnorm) {
    memset(&M, 0, sizeof M);
    memset(slots, 0, sizeof slots);
    memset(active_eids, 0, sizeof active_eids);
    active_count = groups;
    memcpy(active_eids, eids, (size_t)groups * sizeof(int));
    M.c.n_layers = 1; M.c.n_experts = EXPERTS; M.c.topk = TOPK;
    M.c.inter = INTER; M.c.hidden = HIDDEN; M.c.ehid = HIDDEN;
    M.c.post_eps = 1e-6f;
    M.gqx = calloc(1, sizeof *M.gqx);
    M.L = calloc(1, sizeof *M.L);
    M.cache = calloc(1, sizeof *M.cache);
    M.is_queued = calloc(EXPERTS, 1);
    M.is_pinned = calloc(EXPERTS, 1);
    M.cache[0].slots = slots;
    M.cache[0].cap = groups;
    M.cache[0].n = groups;
    M.cache[0].slot_by_expert = malloc(EXPERTS * sizeof(int));
    for (int i = 0; i < EXPERTS; i++) M.cache[0].slot_by_expert[i] = -1;
    GqExp *gx = &M.gqx[0];
    gx->tg = gx->hg = GQ_IQ2_XXS;
    gx->tu = gx->hu = GQ_IQ2_XXS;
    gx->td = gx->hd = GQ_IQ3_XXS;
    int64_t rb2 = gq_row_bytes(gx->hg, HIDDEN);
    int64_t rb3 = gq_row_bytes(gx->hd, INTER);
    gx->hb_g = (int64_t)INTER * rb2;
    gx->hb_u = (int64_t)INTER * rb2;
    gx->hb_d = (int64_t)HIDDEN * rb3;
    sg = malloc(EXPERTS * sizeof(float));
    su = malloc(EXPERTS * sizeof(float));
    sd = malloc(EXPERTS * sizeof(float));
    post = malloc(HIDDEN * sizeof(float));
    for (int e = 0; e < EXPERTS; e++) {
        sg[e] = 0.75f + (float)(e % 7) * 0.125f;
        su[e] = 0.5f + (float)(e % 5) * 0.125f;
        sd[e] = 0.625f + (float)(e % 9) * 0.125f;
    }
    for (int d = 0; d < HIDDEN; d++) post[d] = 0.75f + (float)(d % 13) * 0.01f;
    gx->sg = sg; gx->su = su; gx->sd = sd;
    M.L[0].post_en = postnorm ? post : NULL;
    for (int i = 0; i < groups; i++) {
        int e = eids[i];
        Slot *s = &slots[i];
        s->eid = e;
        s->used = 100 + i;
        M.cache[0].slot_by_expert[e] = i;
        s->gqe = malloc((size_t)(gx->hb_g + gx->hb_u + gx->hb_d));
        uint32_t seed = (uint32_t)(0x9e3779b9u ^ (unsigned)e * 7919u);
        fill_codes(s->gqe, (size_t)gx->hb_g, &seed);
        sane_scales(s->gqe, INTER, rb2, GQ_TYPES[gx->hg].bytes);
        fill_codes(s->gqe + gx->hb_g, (size_t)gx->hb_u, &seed);
        sane_scales(s->gqe + gx->hb_g, INTER, rb2, GQ_TYPES[gx->hu].bytes);
        fill_codes(s->gqe + gx->hb_g + gx->hb_u, (size_t)gx->hb_d, &seed);
        sane_scales(s->gqe + gx->hb_g + gx->hb_u, HIDDEN, rb3, GQ_TYPES[gx->hd].bytes);
    }
    M.clock = 1000;
    g_q36_prefill_timing = &timing;
}
static const int top8_eids[9] = {0, 2, 5, 8, 13, 21, 34, 55, 89};
static const int prefix_eids[10] = {0, 1, 3, 7, 12, 20, 31, 44, 58, 77};
static void make_top8(int *idx, float *val) {
    for (int r = 0; r < ROWS; r++) {
        int k = 0;
        for (int i = 0; i < 9; i++) {
            if (i == r % 9) continue;
            idx[r * TOPK + k] = top8_eids[i];
            val[r * TOPK + k] = 0.25f + 0.03125f * (float)(r + 2 * i + 1);
            k++;
        }
    }
}
static void make_prefix_invalid(int *idx, float *val) {
    for (int r = 0; r < ROWS; r++) {
        int k = 0;
        if (r < 4) {
            idx[r * TOPK + k] = prefix_eids[0]; val[r * TOPK + k++] = 0.375f + r * 0.01f;
            idx[r * TOPK + k] = prefix_eids[1]; val[r * TOPK + k++] = 0.5f + r * 0.01f;
            for (int j = 0; j < 8; j++)
                if (j != 2 * r && j != 2 * r + 1) {
                    idx[r * TOPK + k] = prefix_eids[2 + j];
                    val[r * TOPK + k++] = 0.25f + 0.015625f * (float)(r + j + 1);
                }
        } else {
            for (int j = 0; j < 8; j++) {
                idx[r * TOPK + k] = prefix_eids[2 + j];
                val[r * TOPK + k++] = 0.25f + 0.015625f * (float)(r + j + 1);
            }
        }
    }
}
static void make_decode(int *idx, float *val) {
    for (int k = 0; k < TOPK; k++) {
        idx[k] = top8_eids[k];
        val[k] = 0.375f + 0.03125f * (float)k;
    }
}
static void make_input(float *x, int rows) {
    uint32_t seed = 7733881;
    for (int i = 0; i < rows * HIDDEN; i++)
        x[i] = (float)(rng_next(&seed) % 2001) * 0.0005f - 0.5f;
}
static void run_moe(float *out, const float *x, int rows, const int *idx, const float *val) {
    memset(out, 0, (size_t)rows * HIDDEN * sizeof(float));
    moe_gq_run(&M, 0, x, rows, out, idx, val);
}
static int build_grouped_routes(int rows, int k, const int *idx, const float *val,
                                int *cnt, int **tok_out, float **wt_out) {
    memset(cnt, 0, (EXPERTS + 1) * sizeof(int));
    int total = rows * k;
    for (int r = 0; r < total; r++) if (idx[r] >= 0) cnt[idx[r] + 1]++;
    for (int e = 0; e < EXPERTS; e++) cnt[e + 1] += cnt[e];
    int *fill = malloc(EXPERTS * sizeof(int));
    int *tok = malloc((size_t)total * sizeof(int));
    float *wt = malloc((size_t)total * sizeof(float));
    memcpy(fill, cnt, EXPERTS * sizeof(int));
    for (int r = 0; r < total; r++) if (idx[r] >= 0) {
        int p = fill[idx[r]]++;
        tok[p] = r / k; wt[p] = val[r];
    }
    free(fill);
    *tok_out = tok; *wt_out = wt;
    return total;
}
static int routing_rows_valid(const int *idx, int rows, int k) {
    for (int r = 0; r < rows; r++)
        for (int a = 0; a < k; a++)
            for (int b = a + 1; b < k; b++)
                if (idx[r * k + a] == idx[r * k + b]) return 0;
    return 1;
}
static void hash_bytes(const void *p, size_t n, char out[65]) {
    unsigned char d[32];
    CC_SHA256(p, (CC_LONG)n, d);
    for (int i = 0; i < 32; i++) snprintf(out + 2 * i, 3, "%02x", d[i]);
    out[64] = 0;
}
static void hash_routes(const int *idx, const float *val, size_t n, char out[65]) {
    unsigned char d[32];
    CC_SHA256_CTX ctx; CC_SHA256_Init(&ctx);
    CC_SHA256_Update(&ctx, idx, (CC_LONG)(n * sizeof *idx));
    CC_SHA256_Update(&ctx, val, (CC_LONG)(n * sizeof *val));
    CC_SHA256_Final(d, &ctx);
    for (int i = 0; i < 32; i++) snprintf(out + 2 * i, 3, "%02x", d[i]);
    out[64] = 0;
}
static void hash_model_weights(char out[65]) {
    unsigned char d[32];
    CC_SHA256_CTX ctx; CC_SHA256_Init(&ctx);
    GqExp *gx = &M.gqx[0];
    for (int i = 0; i < active_count; i++)
        CC_SHA256_Update(&ctx, slots[i].gqe,
                         (CC_LONG)(gx->hb_g + gx->hb_u + gx->hb_d));
    CC_SHA256_Update(&ctx, gx->sg, EXPERTS * sizeof(float));
    CC_SHA256_Update(&ctx, gx->su, EXPERTS * sizeof(float));
    CC_SHA256_Update(&ctx, gx->sd, EXPERTS * sizeof(float));
    CC_SHA256_Update(&ctx, post, HIDDEN * sizeof(float));
    CC_SHA256_Final(d, &ctx);
    for (int i = 0; i < 32; i++) snprintf(out + 2 * i, 3, "%02x", d[i]);
    out[64] = 0;
}
static int write_file(const char *path, const void *p, size_t n) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(p, 1, n, f) == n;
    if (fclose(f)) ok = 0;
    return ok;
}
static int read_file(const char *path, void *p, size_t n) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    int ok = fread(p, 1, n, f) == n;
    if (fclose(f)) ok = 0;
    return ok;
}
static int finite_output(const float *out, int rows) {
    for (int i = 0; i < rows * HIDDEN; i++) if (!isfinite(out[i])) return 0;
    return 1;
}
static void snapshot_slots(char *out, size_t cap) {
    size_t off = 0;
    for (int i = 0; i < active_count; i++) {
        int n = snprintf(out + off, cap - off, "%d:%llu:%llu:%u;",
                         slots[i].eid, (unsigned long long)slots[i].used,
                         (unsigned long long)slots[i].busy, (unsigned)M.hits);
        if (n < 0 || (size_t)n >= cap - off) break;
        off += (size_t)n;
    }
}
static void reset_test_state(void) {
    c31_qual_fail_body_eid = -1;
    c31_qual_force_act_failure_eid = -1;
    c31_qual_pair_completed = 0;
    c31_qual_canonical_count = 0;
    memset(c31_qual_canonical_order, 0, sizeof c31_qual_canonical_order);
    c31_qual_pthread_create_fail = 0;
    c31_qual_join_failure_after_real_join = 0;
    c31_qual_force_observer_incomplete = 0;
    c31_qual_reset_observer_switch = 1;
    c31_qual_fail_size_once = 0;
    c31_qual_live_allocations = 0;
    memset(c31_qual_allocations, 0, sizeof c31_qual_allocations);
    track_overflow = 0;
    failures = 0;
#ifndef C31_QUAL_BASELINE
    memset(&c31_diag, 0, sizeof c31_diag);
    c31_diag_report_registered = 0;
    memset(&c31_opportunity, 0, sizeof c31_opportunity);
    c31_opportunity_report_registered = 0;
#endif
    g_q36_prefill_timing = &timing;
    g_exec.on = 0;
}
static int configure_shape(const char *shape, int postnorm, int *idx, float *val) {
    if (!strcmp(shape, "prefix")) {
        setup_model(prefix_eids, 10, postnorm);
        make_prefix_invalid(idx, val);
        return 10;
    }
    setup_model(top8_eids, 9, postnorm);
    make_top8(idx, val);
    return 9;
}

#ifdef C31_QUAL_BASELINE
int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : ".";
    int idx[ROWS * TOPK]; float val[ROWS * TOPK];
    float *x = malloc(OUT_BYTES), *out = malloc(OUT_BYTES);
    if (argc > 2 && !strcmp(argv[2], "decode")) {
        setup_model(top8_eids, 9, 0);
        setenv("GQ_NODECODE", "1", 1);
        make_decode(idx, val); make_input(x, 1);
        memset(out, 0, OUT_BYTES);
        moe_gq_run(&M, 0, x, 1, out, idx, val);
        char path[512];
        snprintf(path, sizeof path, "%s/canon_decode.bin", dir);
        return write_file(path, out, (size_t)HIDDEN * sizeof(float)) ? 0 : 2;
    }
    if (argc > 2 && !strcmp(argv[2], "exact")) {
        setenv("GQ_EXACT", "1", 1);
        setup_model(top8_eids, 9, 0);
        make_top8(idx, val); make_input(x, ROWS);
        run_moe(out, x, ROWS, idx, val);
        char path[512];
        snprintf(path, sizeof path, "%s/canon_exact.bin", dir);
        return write_file(path, out, OUT_BYTES) ? 0 : 2;
    }
    const char *shapes[] = {"top8", "prefix", "top8norm"};
    for (int i = 0; i < 3; i++) {
        int norm = i == 2;
        if (!strcmp(shapes[i], "prefix")) {
            setup_model(prefix_eids, 10, norm); make_prefix_invalid(idx, val);
        } else {
            setup_model(top8_eids, 9, norm); make_top8(idx, val);
        }
        make_input(x, ROWS);
        unsetenv("COLI_C31_DRY"); unsetenv("COLI_C31_DIAG");
        run_moe(out, x, ROWS, idx, val);
        char path[512];
        snprintf(path, sizeof path, "%s/canon_%s.bin", dir, shapes[i]);
        if (!write_file(path, out, OUT_BYTES)) return 2;
        printf("{\"kind\":\"baseline\",\"shape\":\"%s\",\"finite\":%s}\n",
               shapes[i], finite_output(out, ROWS) ? "true" : "false");
    }
    return 0;
}
#else
static int load_expected(const char *dir, const char *shape, float *out) {
    char path[512];
    snprintf(path, sizeof path, "%s/canon_%s.bin", dir, shape);
    return read_file(path, out, OUT_BYTES);
}
static void check_canonical_and_cache(float *out, const float *ref,
                                      int groups, const int *ids) {
    check(finite_output(out, ROWS), "actual_output_finite");
    check(memcmp(out, ref, OUT_BYTES) == 0, "actual_output_byte_identical");
    check((int)M.hits == groups, "cache_hits_once_per_canonical_or_pair_group");
    check(M.clock == 1000u + (unsigned)groups, "cache_recency_committed_once_per_group");
    check(M.cache[0].n == groups, "pair_did_not_admit_additional_cache_slots");
    check(c31_qual_canonical_count == groups - 2, "canonical_continuation_group_count");
    int n = 0;
    for (int i = 0; i < groups; i++)
        if (ids[i] != ids[0] && ids[i] != ids[1]) {
            check(n < c31_qual_canonical_count &&
                  c31_qual_canonical_order[n] == ids[i],
                  "canonical_continuation_order");
            n++;
        }
    check(n == groups - 2, "canonical_continuation_complete");
    for (int i = 0; i < groups; i++) {
        int e = ids[i], slot = M.cache[0].slot_by_expert[e];
        check(slot >= 0 && slots[slot].busy == 0, "slot_released_after_completed_group");
        check(slots[slot].used == 1001u + (uint64_t)i, "canonical_hit_recency_order");
        check(M.ehit && M.ehit[0][e], "expert_access_marked");
    }
}
static int scenario(const char *name, const char *dir) {
    reset_test_state();
    omp_set_dynamic(0);
    omp_set_num_threads(6);
    int idx[ROWS * TOPK]; float val[ROWS * TOPK];
    int groups;
    int norm = !strcmp(name, "D");
    groups = configure_shape(!strcmp(name, "E") ? "prefix" : "top8",
                             norm, idx, val);
    if (!routing_rows_valid(idx, ROWS, TOPK)) check(0, "distinct_expert_ids_per_token");
    else check(1, "distinct_expert_ids_per_token");
    float *x = malloc(OUT_BYTES), *out = malloc(OUT_BYTES), *ref = malloc(OUT_BYTES);
    make_input(x, ROWS);
    const char *ref_shape = norm ? "top8norm" : (groups == 10 ? "prefix" : "top8");
    if (!load_expected(dir, ref_shape, ref)) {
        fprintf(stderr, "missing canonical reference %s\n", ref_shape);
        return 2;
    }
    char x_before[65], x_after[65], weights_before[65], weights_after[65];
    char route_before[65], route_after[65];
    hash_bytes(x, OUT_BYTES, x_before);
    hash_routes(idx, val, ROWS * TOPK, route_before);
    hash_model_weights(weights_before);
    uint64_t start_clock = M.clock;
    char before[2048], after[2048];
    snapshot_slots(before, sizeof before);

    if (!strcmp(name, "A") || !strcmp(name, "A0")) {
        if (!strcmp(name, "A")) unsetenv("COLI_C31_DRY");
        else setenv("COLI_C31_DRY", "0", 1);
        setenv("COLI_C31_DIAG", "1", 1);
        run_moe(out, x, ROWS, idx, val);
        check(memcmp(out, ref, OUT_BYTES) == 0, "disabled_matches_pre_c31_baseline");
        check(c31_diag.attempts == 0 && c31_diag.refused == 0, "disabled_not_counted_as_attempt");
        check(c31_qual_pair_completed == 0, "disabled_pair_not_executed");
    } else if (!strcmp(name, "B") || !strcmp(name, "D")) {
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        run_moe(out, x, ROWS, idx, val);
        check_canonical_and_cache(out, ref, groups, active_eids);
        check(c31_qual_pair_completed == 1, "one_prefix_pair_executed");
        check(c31_diag.attempts == 1 && c31_diag.completed_pairs == 1 &&
              c31_diag.cooperative_groups == 2 && c31_diag.refused == 0,
              "execution_accounting_completed_pair");
        if (!strcmp(name, "B")) {
            check(groups >= 8 && M.c.n_experts == 256 && M.c.topk == 8,
                  "realistic_256_expert_top8_fixture");
            check(groups % 2 == 1, "odd_nonempty_group_count");
            check(c31_diag.width_samples == 1 &&
                  c31_diag.first_width_min == 10 && c31_diag.second_width_min == 10,
                  "first_two_realistic_group_widths_recorded");
            check(omp_get_max_threads() == 6, "invoking_openmp_setting_restored");
        }
    } else if (!strcmp(name, "C")) {
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        run_moe(out, x, ROWS, idx, val);
        check_canonical_and_cache(out, ref, groups, active_eids);
        check(c31_diag.completed_pairs == 1 &&
              c31_diag.canonical_after_pair_groups == (unsigned long long)(groups - 2),
              "additional_groups_continue_canonically");
    } else if (!strcmp(name, "E")) {
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        run_moe(out, x, ROWS, idx, val);
        check(memcmp(out, ref, OUT_BYTES) == 0, "ineligible_prefix_canonical_output");
        check(c31_diag.attempts == 1 && c31_diag.refused == 1 &&
              c31_diag.refusal[C31_REF_WIDTH] == 1 && c31_qual_pair_completed == 0,
              "prefix_width_refusal_reason");
        check(c31_diag.first_width_min == 4 && c31_diag.second_width_min == 4,
              "only_ineligible_prefix_widths_considered");
        check(M.cache[0].n == 10 && M.hits == (unsigned)groups,
              "valid_later_groups_not_searched_or_reordered");
    } else if (!strcmp(name, "F") || !strcmp(name, "F2") || !strcmp(name, "N") ||
               !strcmp(name, "SW")) {
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        if (!strcmp(name, "F")) g_q36_prefill_timing = NULL;
        if (!strcmp(name, "N")) g_exec.on = 1;
        if (!strcmp(name, "SW")) setenv("COLI_C31_DRY", "2", 1);
        if (!strcmp(name, "F2")) {
            setenv("GQ_NODECODE", "1", 1);
            make_decode(idx, val);
            make_input(x, 1);
            float dec_ref[HIDDEN];
            char path[512];
            snprintf(path, sizeof path, "%s/canon_decode.bin", dir);
            check(read_file(path, dec_ref, sizeof dec_ref), "decode_reference_available");
            memset(out, 0, OUT_BYTES);
            moe_gq_run(&M, 0, x, 1, out, idx, val);
            check(memcmp(out, dec_ref, sizeof dec_ref) == 0,
                  "decode_refusal_keeps_canonical_output");
        } else {
            run_moe(out, x, ROWS, idx, val);
            check(memcmp(out, ref, OUT_BYTES) == 0, "refusal_keeps_canonical_output");
        }
        if (!strcmp(name, "SW"))
            check(c31_diag.attempts == 0 && c31_qual_pair_completed == 0,
                  "invalid_switch_not_counted_as_attempt");
        else {
            check(c31_diag.refused == 1 && c31_diag.completed_pairs == 0,
                  "phase_or_instrumentation_refusal");
            if (!strcmp(name, "F"))
                check(c31_diag.refusal[C31_REF_PHASE] == 1, "verify_phase_refused");
            if (!strcmp(name, "N"))
                check(c31_diag.refusal[C31_REF_EXEC_PROFILE] == 1, "instrumentation_refused");
            if (!strcmp(name, "F2"))
                check(c31_diag.refusal[C31_REF_PHASE] == 1, "decode_phase_refused");
        }
    } else if (!strcmp(name, "G")) {
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        int *cnt = malloc((EXPERTS + 1) * sizeof(int));
        int *tok = NULL; float *wt = NULL;
        build_grouped_routes(ROWS, TOPK, idx, val, cnt, &tok, &wt);
        int e = active_eids[0], si = M.cache[0].slot_by_expert[e];
        M.cache[0].slot_by_expert[e] = -1; slots[si].eid = -1;
        snapshot_slots(before, sizeof before);
        int pair1 = -1, pair2 = -1;
        int result = c31_pair_attempt(&M, 0, ROWS, HIDDEN, INTER, x, cnt, tok, wt,
                                      out, &pair1, &pair2);
        check(result == C31_REFUSED && c31_diag.refusal[C31_REF_NOT_RESIDENT] == 1,
              "cache_residency_refusal");
        snapshot_slots(after, sizeof after);
        check(M.hits == 0 && M.clock == start_clock && slots[0].busy == 0 &&
              strcmp(before, after) == 0,
              "provisional_refusal_did_not_change_cache");
        free(cnt); free(tok); free(wt);
    } else if (!strcmp(name, "H")) {
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        c31_qual_track_allocations = 1;
        c31_qual_fail_size = (10 * HIDDEN / 32 + 1) * (int)sizeof(float);
        __atomic_store_n(&c31_qual_fail_size_once, 1, __ATOMIC_RELEASE);
        run_moe(out, x, ROWS, idx, val);
        c31_qual_track_allocations = 0;
        check(memcmp(out, ref, OUT_BYTES) == 0, "partial_activation_alloc_fallback_output");
        check(c31_qual_live_allocations == 0 && !track_overflow,
              "partial_activation_allocations_released");
        check(c31_diag.refusal[C31_REF_SCRATCH_OOM] == 1 &&
              c31_diag.completed_pairs == 0, "allocation_refusal_not_execution");
        check(M.hits == (unsigned)groups, "allocation_refusal_no_double_count");
        check(M.clock == start_clock + (unsigned)groups,
              "allocation_refusal_recency_only_from_canonical_fallback");
    } else if (!strcmp(name, "helper-create")) {
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        c31_qual_track_allocations = 1;
        c31_qual_pthread_create_fail = 1;
        run_moe(out, x, ROWS, idx, val);
        c31_qual_track_allocations = 0;
        check(memcmp(out, ref, OUT_BYTES) == 0, "helper_creation_refusal_fallback_output");
        check(c31_qual_live_allocations == 0 && M.hits == (unsigned)groups,
              "helper_creation_refusal_releases_provisional_state");
        check(c31_diag.refusal[C31_REF_HELPER_CREATE] == 1 &&
              c31_diag.completed_pairs == 0, "helper_creation_refusal_accounting");
    } else if (!strcmp(name, "no-diag")) {
        setenv("COLI_C31_DRY", "1", 1); unsetenv("COLI_C31_DIAG");
        run_moe(out, x, ROWS, idx, val);
        check(c31_qual_pair_completed == 1 &&
              memcmp(out, ref, OUT_BYTES) == 0, "diagnostics_off_keeps_actual_execution");
        check(c31_diag.attempts == 0 && c31_diag.completed_pairs == 0,
              "diagnostics_off_emits_no_accounting");
    } else if (!strcmp(name, "exact")) {
        setenv("GQ_EXACT", "1", 1);
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        float *exact_ref = malloc(OUT_BYTES);
        check(load_expected(dir, "exact", exact_ref), "exact_reference_available");
        run_moe(out, x, ROWS, idx, val);
        check(c31_diag.refusal[C31_REF_EXACT] == 1 && c31_qual_pair_completed == 0,
              "exact_mode_refused_before_dispatch");
        check(finite_output(out, ROWS) && memcmp(out, exact_ref, OUT_BYTES) == 0,
              "exact_mode_canonical_output");
        free(exact_ref);
    } else if (!strcmp(name, "representation") || !strcmp(name, "nested") ||
               !strcmp(name, "budget") || !strcmp(name, "busy") ||
               !strcmp(name, "queued")) {
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        int *cnt = malloc((EXPERTS + 1) * sizeof(int));
        int *tok = NULL; float *wt = NULL;
        build_grouped_routes(ROWS, TOPK, idx, val, cnt, &tok, &wt);
        int pair1 = -1, pair2 = -1, result = C31_REFUSED;
        if (!strcmp(name, "representation")) {
            M.gqx[0].hb_g++;
            result = c31_pair_attempt(&M, 0, ROWS, HIDDEN, INTER, x, cnt, tok,
                                      wt, out, &pair1, &pair2);
            check(result == C31_REFUSED &&
                  c31_diag.refusal[C31_REF_REPRESENTATION] == 1,
                  "unsupported_weight_representation_refused");
            M.gqx[0].hb_g--;
        } else if (!strcmp(name, "budget")) {
            int prior_dynamic = omp_get_dynamic();
            omp_set_dynamic(1);
            result = c31_pair_attempt(&M, 0, ROWS, HIDDEN, INTER, x, cnt, tok,
                                      wt, out, &pair1, &pair2);
            omp_set_dynamic(prior_dynamic);
            check(result == C31_REFUSED &&
                  c31_diag.refusal[C31_REF_BUDGET] == 1,
                  "insufficient_worker_budget_refused");
        } else if (!strcmp(name, "busy")) {
            slots[0].busy = 1;
            result = c31_pair_attempt(&M, 0, ROWS, HIDDEN, INTER, x, cnt, tok,
                                      wt, out, &pair1, &pair2);
            check(result == C31_REFUSED && c31_diag.refusal[C31_REF_BUSY] == 1 &&
                  slots[0].busy == 1, "active_slot_owner_blocks_pair_admission");
            slots[0].busy = 0;
        } else if (!strcmp(name, "queued")) {
            M.is_queued[active_eids[0]] = 1;
            result = c31_pair_attempt(&M, 0, ROWS, HIDDEN, INTER, x, cnt, tok,
                                      wt, out, &pair1, &pair2);
            check(result == C31_REFUSED && c31_diag.refusal[C31_REF_QUEUED] == 1,
                  "pilot_queued_slot_blocks_pair_admission");
            M.is_queued[active_eids[0]] = 0;
        } else {
            #pragma omp parallel num_threads(2)
            {
                #pragma omp single
                result = c31_pair_attempt(&M, 0, ROWS, HIDDEN, INTER, x, cnt,
                                          tok, wt, out, &pair1, &pair2);
            }
            check(result == C31_REFUSED &&
                  c31_diag.refusal[C31_REF_NESTED] == 1,
                  "nested_openmp_refused");
        }
        check(M.hits == 0 && M.clock == start_clock &&
              slots[0].busy == 0 && c31_qual_pair_completed == 0,
              "pre_dispatch_control_did_not_access_cache_or_compute");
        free(cnt); free(tok); free(wt);
    } else if (!strcmp(name, "observer")) {
        unsetenv("COLI_C31_OPPORTUNITY_OBS");
        unsetenv("COLI_C31_DRY");
        run_moe(out, x, ROWS, idx, val);
        check(c31_opportunity.observations == 0 && c31_opportunity.emitted == 0,
              "disabled_observer_strict_noop");
        check(memcmp(out, ref, OUT_BYTES) == 0,
              "disabled_observer_preserves_canonical_output");

        reset_test_state();
        memset(out, 0, OUT_BYTES);
        setup_model(top8_eids, 9, 0);
        make_top8(idx, val);
        make_input(x, ROWS);
        setenv("COLI_C31_OPPORTUNITY_OBS", "1", 1);
        run_moe(out, x, ROWS, idx, val);
        check(memcmp(out, ref, OUT_BYTES) == 0,
              "enabled_observer_preserves_canonical_output");
        check(c31_opportunity.observations == 1 &&
              c31_opportunity.emitted == 1 && c31_opportunity.dropped == 0,
              "enabled_observer_single_complete_snapshot");
        check(M.hits == (unsigned)groups && M.clock == start_clock + (unsigned)groups,
              "enabled_observer_preserves_cache_accounting");

        reset_test_state();
        setenv("COLI_C31_OPPORTUNITY_OBS", "1", 1);
        int *cnt = malloc((EXPERTS + 1) * sizeof(int));
        memset(cnt, 0, (EXPERTS + 1) * sizeof(int));
        for (int e = 0; e < 40; e++) cnt[e + 1] = cnt[e] + 10;
        for (int e = 40; e < EXPERTS; e++) cnt[e + 1] = cnt[e];
        c31_opportunity_observe(&M, 0, ROWS, HIDDEN, INTER, cnt);
        check(c31_opportunity.observations == 1 &&
              c31_opportunity.emitted == 1 && c31_opportunity.truncations == 0,
              "observer_captures_more_than_thirty_two_groups");
        free(cnt);

        reset_test_state();
        setenv("COLI_C31_OPPORTUNITY_OBS", "1", 1);
        M.c.n_experts = 257;
        free(M.cache[0].slot_by_expert);
        M.cache[0].slot_by_expert = malloc(257 * sizeof(int));
        for (int i = 0; i < 257; i++) M.cache[0].slot_by_expert[i] = -1;
        free(M.is_queued);
        M.is_queued = calloc(257, 1);
        cnt = malloc(258 * sizeof(int));
        memset(cnt, 0, 258 * sizeof(int));
        for (int e = 0; e < 257; e++) cnt[e + 1] = cnt[e] + 10;
        c31_opportunity_observe(&M, 0, ROWS, HIDDEN, INTER, cnt);
        check(c31_opportunity.observations == 1 &&
              c31_opportunity.truncations == 1,
              "group_cap_overflow_explicitly_truncated");
        M.c.n_experts = EXPERTS;
        free(M.cache[0].slot_by_expert);
        M.cache[0].slot_by_expert = malloc(EXPERTS * sizeof(int));
        for (int i = 0; i < EXPERTS; i++) M.cache[0].slot_by_expert[i] = -1;
        free(M.is_queued);
        M.is_queued = calloc(EXPERTS, 1);
        free(cnt);

        reset_test_state();
        setenv("COLI_C31_OPPORTUNITY_OBS", "1", 1);
        cnt = malloc((EXPERTS + 1) * sizeof(int));
        memset(cnt, 0, (EXPERTS + 1) * sizeof(int));
        for (int e = 0; e < EXPERTS; e++) cnt[e + 1] = cnt[e] + 10;
        for (int i = 0; i < C31_OP_SNAPSHOT_LIMIT; i++)
            c31_opportunity_observe(&M, 0, ROWS, HIDDEN, INTER, cnt);
        check(c31_opportunity.observations == C31_OP_SNAPSHOT_LIMIT &&
              c31_opportunity.emitted == C31_OP_SNAPSHOT_LIMIT &&
              c31_opportunity.dropped == 0,
              "exact_observation_ceiling");
        memset(&c31_opportunity, 0, sizeof c31_opportunity);
        for (int i = 0; i <= C31_OP_SNAPSHOT_LIMIT; i++)
            c31_opportunity_observe(&M, 0, ROWS, HIDDEN, INTER, cnt);
        check(c31_opportunity.observations == C31_OP_SNAPSHOT_LIMIT + 1 &&
              c31_opportunity.emitted == C31_OP_SNAPSHOT_LIMIT &&
              c31_opportunity.dropped == 1,
              "observation_cap_overflow_stream_limit");
        check(c31_opportunity.truncations == 0,
              "exact_observation_ceiling_without_group_overflow");
        free(cnt);

        reset_test_state();
        setenv("COLI_C31_OPPORTUNITY_OBS", "1", 1);
        slots[0].busy = 1;
        M.is_queued[active_eids[1]] = 1;
        cnt = malloc((EXPERTS + 1) * sizeof(int));
        int *tok = NULL; float *wt = NULL;
        memset(cnt, 0, (EXPERTS + 1) * sizeof(int));
        build_grouped_routes(ROWS, TOPK, idx, val, cnt, &tok, &wt);
        c31_opportunity_observe(&M, 0, ROWS, HIDDEN, INTER, cnt);
        check(c31_opportunity.incomplete == 0 &&
              c31_opportunity.observations == 1,
              "busy_queued_snapshot_remains_complete");
        slots[0].busy = 0;
        M.is_queued[active_eids[1]] = 0;
        free(cnt); free(tok); free(wt);

        reset_test_state();
        setenv("COLI_C31_OPPORTUNITY_OBS", "1", 1);
        c31_qual_force_observer_incomplete = 1;
        cnt = malloc((EXPERTS + 1) * sizeof(int));
        tok = NULL; wt = NULL;
        memset(cnt, 0, (EXPERTS + 1) * sizeof(int));
        build_grouped_routes(ROWS, TOPK, idx, val, cnt, &tok, &wt);
        c31_opportunity_observe(&M, 0, ROWS, HIDDEN, INTER, cnt);
        check(c31_opportunity.incomplete == 1,
              "incomplete_cache_observation_unknown");
        free(cnt); free(tok); free(wt);

        reset_test_state();
        setenv("COLI_C31_OPPORTUNITY_OBS", "1", 1);
        M.gqx[0].hd = GQ_IQ3_S;
        cnt = malloc((EXPERTS + 1) * sizeof(int));
        tok = NULL; wt = NULL;
        memset(cnt, 0, (EXPERTS + 1) * sizeof(int));
        build_grouped_routes(ROWS, TOPK, idx, val, cnt, &tok, &wt);
        c31_opportunity_observe(&M, 0, ROWS, HIDDEN, INTER, cnt);
        check(c31_opportunity.observations == 1,
              "unsupported_quantization_snapshot_recorded");
        M.gqx[0].hd = GQ_IQ3_XXS;
        free(cnt); free(tok); free(wt);
    } else if (!strcmp(name, "scratch-bound")) {
        size_t bytes = 0, product = 0, sum = 0;
        check(c31_scratch_bytes(16, 16, 200000, 200000, &bytes) &&
              bytes > (size_t)64 * 1024 * 1024,
              "both_experts_scratch_bound_calculated");
        check(!c31_size_mul(SIZE_MAX, 2, &product) &&
              !c31_size_add(SIZE_MAX, 1, &sum),
              "scratch_size_arithmetic_overflow_refused");
    } else if (!strcmp(name, "postfail")) {
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        int *cnt = malloc((EXPERTS + 1) * sizeof(int));
        int *tok = NULL; float *wt = NULL;
        build_grouped_routes(ROWS, TOPK, idx, val, cnt, &tok, &wt);
        c31_qual_track_allocations = 1;
        c31_qual_fail_body_eid = active_eids[1];
        memset(out, 0, OUT_BYTES);
        int pair1 = -1, pair2 = -1;
        int result = c31_pair_attempt(&M, 0, ROWS, HIDDEN, INTER, x, cnt, tok,
                                      wt, out, &pair1, &pair2);
        c31_qual_track_allocations = 0;
        check(result == C31_FAILED, "postdispatch_failure_is_not_refusal");
        check(memcmp(out, (float[ROWS * HIDDEN]){0}, OUT_BYTES) == 0,
              "failed_pair_did_not_accumulate_partial_output");
        check(c31_qual_live_allocations == 0 && slots[0].busy == 0 && slots[1].busy == 0,
              "joined_failed_pair_released_owned_resources");
        check(c31_diag.postdispatch_failures == 1 && c31_diag.refused == 0 &&
              c31_diag.completed_pairs == 0, "postdispatch_failure_accounting");
        free(cnt); free(tok); free(wt);
    } else if (!strcmp(name, "act-fail")) {
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        int *cnt = malloc((EXPERTS + 1) * sizeof(int));
        int *tok = NULL; float *wt = NULL;
        build_grouped_routes(ROWS, TOPK, idx, val, cnt, &tok, &wt);
        c31_qual_track_allocations = 1;
        c31_qual_fail_size = (10 * HIDDEN / 32 + 1) * (int)sizeof(float);
        c31_qual_fail_size_once = 0;
        c31_qual_force_act_failure_eid = active_eids[0];
        memset(out, 0, OUT_BYTES);
        int pair1 = -1, pair2 = -1;
        int result = c31_pair_attempt(&M, 0, ROWS, HIDDEN, INTER, x, cnt, tok,
                                      wt, out, &pair1, &pair2);
        c31_qual_track_allocations = 0;
        c31_qual_force_act_failure_eid = -1;
        check(result == C31_FAILED, "gq_act_set_failure_is_postdispatch_failure");
        check(c31_qual_live_allocations == 0, "gq_act_set_partial_allocations_released");
        check(!track_overflow, "gq_act_allocation_tracker_complete");
        check(slots[0].busy == 0 && slots[1].busy == 0,
              "gq_act_set_slot_holds_released");
        check(memcmp(out, (float[ROWS * HIDDEN]){0}, OUT_BYTES) == 0 &&
              c31_diag.postdispatch_failures == 1,
              "gq_act_set_failure_does_not_accumulate_or_replay");
        free(cnt); free(tok); free(wt);
    } else if (!strcmp(name, "join-fail")) {
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        c31_qual_join_failure_after_real_join = 1;
        run_moe(out, x, ROWS, idx, val);
        check(0, "join_failure_must_terminate");
    } else if (!strcmp(name, "fatal-body")) {
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        c31_qual_fail_body_eid = active_eids[1];
        run_moe(out, x, ROWS, idx, val);
        check(0, "postdispatch_failure_must_not_fallback");
    } else if (!strcmp(name, "wbudget")) {
        /* F01 workforce-budget authority. Each invocation calls the real
         * c31_pair_attempt() admission boundary, which reads the invoking
         * thread budget through omp_get_max_threads(); no predicate is
         * simulated. The prototype requests two teams of three threads. */
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        int *cnt = malloc((EXPERTS + 1) * sizeof(int));
        int *tok = NULL; float *wt = NULL;
        build_grouped_routes(ROWS, TOPK, idx, val, cnt, &tok, &wt);
        int pair1 = -1, pair2 = -1, result;
        char cname[80];
        for (int budget = 1; budget <= 5; budget++) {
            omp_set_num_threads(budget);
            memset(&c31_diag, 0, sizeof c31_diag);
            result = c31_pair_attempt(&M, 0, ROWS, HIDDEN, INTER, x, cnt, tok,
                                      wt, out, &pair1, &pair2);
            snprintf(cname, sizeof cname, "worker_budget_%d_refused", budget);
            check(result == C31_REFUSED &&
                  c31_diag.refusal[C31_REF_BUDGET] == 1 &&
                  c31_diag.refused == 1 && c31_diag.attempts == 1, cname);
            check(omp_get_max_threads() == budget,
                  "worker_budget_invoking_setting_unchanged_after_refusal");
            check(M.hits == 0 && M.clock == start_clock &&
                  c31_qual_pair_completed == 0,
                  "worker_budget_refusal_no_cache_or_compute");
        }
        omp_set_num_threads(6);
        memset(&c31_diag, 0, sizeof c31_diag);
        result = c31_pair_attempt(&M, 0, ROWS, HIDDEN, INTER, x, cnt, tok,
                                  wt, out, &pair1, &pair2);
        check(result == C31_COMPLETED, "worker_budget_6_eligible_execution");
        check(c31_diag.completed_pairs == 1 && c31_diag.refused == 0 &&
              c31_diag.attempts == 1 && c31_qual_pair_completed == 1,
              "worker_budget_6_pair_completed");
        check(omp_get_max_threads() == 6,
              "worker_budget_invoking_setting_restored_after_success");
        /* Above six: minimum-threshold behavior remains eligible. */
        omp_set_num_threads(8);
        memset(&c31_diag, 0, sizeof c31_diag);
        result = c31_pair_attempt(&M, 0, ROWS, HIDDEN, INTER, x, cnt, tok,
                                  wt, out, &pair1, &pair2);
        check(result == C31_COMPLETED &&
              c31_diag.refusal[C31_REF_BUDGET] == 0 &&
              c31_diag.completed_pairs == 1,
              "worker_budget_above_6_remains_eligible");
        check(omp_get_max_threads() == 8,
              "worker_budget_invoking_setting_restored_above_6");
        free(cnt); free(tok); free(wt);
    } else if (!strcmp(name, "wbudget-limit")) {
        /* F01 insufficient OpenMP thread limit. The launcher must set
         * OMP_THREAD_LIMIT below 6 so the real omp_get_thread_limit()
         * admission read is the binding constraint; the invoked budget is
         * held at six so the worker-count check is not the trigger. */
        setenv("COLI_C31_DRY", "1", 1); setenv("COLI_C31_DIAG", "1", 1);
        check(omp_get_thread_limit() < 6, "thread_limit_control_below_six");
        int *cnt = malloc((EXPERTS + 1) * sizeof(int));
        int *tok = NULL; float *wt = NULL;
        build_grouped_routes(ROWS, TOPK, idx, val, cnt, &tok, &wt);
        int pair1 = -1, pair2 = -1;
        omp_set_num_threads(6);
        check(omp_get_max_threads() == 6, "thread_limit_control_budget_six");
        int result = c31_pair_attempt(&M, 0, ROWS, HIDDEN, INTER, x, cnt, tok,
                                      wt, out, &pair1, &pair2);
        check(result == C31_REFUSED &&
              c31_diag.refusal[C31_REF_BUDGET] == 1 &&
              c31_diag.refused == 1 && c31_diag.attempts == 1,
              "insufficient_thread_limit_refused");
        check(omp_get_max_threads() == 6,
              "thread_limit_refusal_invoking_setting_unchanged");
        check(M.hits == 0 && M.clock == start_clock &&
              c31_qual_pair_completed == 0,
              "thread_limit_refusal_no_cache_or_compute");
        free(cnt); free(tok); free(wt);
    } else {
        check(0, "known_scenario");
    }

    if (strcmp(name, "G") && strcmp(name, "F2") && strcmp(name, "postfail") &&
        strcmp(name, "join-fail") && strcmp(name, "fatal-body") && strcmp(name, "exact")) {
        hash_bytes(x, OUT_BYTES, x_after);
        hash_routes(idx, val, ROWS * TOPK, route_after);
        hash_model_weights(weights_after);
        check(strcmp(x_before, x_after) == 0, "all_input_bytes_preserved");
        check(strcmp(route_before, route_after) == 0, "all_routing_bytes_preserved");
        check(strcmp(weights_before, weights_after) == 0, "all_weight_bytes_preserved");
        snapshot_slots(after, sizeof after);
        if (!strcmp(name, "A") || !strcmp(name, "A0") || !strcmp(name, "SW")) {
            check(M.clock >= start_clock, "canonical_cache_state_observed");
        } else if (!strcmp(name, "B") || !strcmp(name, "C") || !strcmp(name, "D")) {
            check(c31_qual_pair_completed == 1, "pair_execution_observed");
        }
    }
    printf("{\"kind\":\"summary\",\"scenario\":\"%s\",\"fail\":%d,\"status\":\"%s\"}\n",
           name, failures, failures ? "failed" : "passed");
    return failures ? 1 : 0;
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: qual_c31 SCENARIO [reference-dir]\n"); return 2; }
    const char *dir = argc > 2 ? argv[2] : ".";
    return scenario(argv[1], dir);
}
#endif
