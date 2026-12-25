/* C31-03A — Model-free cooperative expert ACQUISITION qualification.
 *
 * Investigates whether two consecutive required experts can be safely held
 * through the canonical cache-acquisition mechanism (expert_fetch /
 * expert_hold), isolated from production execution.  The production
 * translation unit is included so every scenario exercises the real cache
 * primitives (slot_indexed, slot_victim, cache_hide, cache_publish,
 * slot_hold, slot_release, expert_hold, ehit_mark) and the real integer
 * kernels; no model, Metal, or service starts.
 *
 * The experimental acquisition orchestrator below is TEST-ONLY: it is never
 * linked into production and never changes c31_pair_attempt's eligibility.
 *
 * Load-step substitution (documented, conservative): the real
 * load_expert_merged() needs a container (GGUF packed slab / st_store) and is
 * therefore not model-free.  For a non-resident expert the fixture runs the
 * REAL expert_fetch miss-path cache logic with the real primitives in
 * canonical order (slot_victim -> cache_hide -> [deterministic synthetic
 * fill] -> cache_publish -> slot_hold), substituting only the disk read.
 * That substituted step is invariant production code: it runs outside
 * g_pilot_mx and touches only the target slot, identical whether or not the
 * first expert is held.  The real expert_fetch IS exercised end-to-end for
 * the hit, queued-wait, and all-held-abort branches.
 *
 * Build (from c/):
 *   clang -O1 -g -fno-omit-frame-pointer -Xclang -fopenmp \
 *     -I/opt/homebrew/opt/libomp/include tests/qual_c31_acquire.c \
 *     -o build/c31-03a/qual-c31-acquire \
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

#define EXPERTS 256
#define TOPK 8
#define ROWS 12
#define HIDDEN 2048
#define INTER 512
#define MAX_CAP 8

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
static float *sg, *su, *sd, *post;
static Q36PrefillTiming timing;
static int64_t gqe_total;   /* hb_g + hb_u + hb_d for the held types */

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
/* Deterministic per-expert weight bytes, identical to the qual_c31 fixture
 * convention so a slot filled here matches one pre-resident by setup. */
static void fill_slot(Model *m, int layer, int eid, Slot *s) {
    GqExp *gx = &m->gqx[layer];
    int64_t rb2 = gq_row_bytes(gx->hg, HIDDEN);
    int64_t rb3 = gq_row_bytes(gx->hd, INTER);
    uint32_t seed = (uint32_t)(0x9e3779b9u ^ (unsigned)eid * 7919u);
    fill_codes(s->gqe, (size_t)gx->hb_g, &seed);
    sane_scales(s->gqe, INTER, rb2, GQ_TYPES[gx->hg].bytes);
    fill_codes(s->gqe + gx->hb_g, (size_t)gx->hb_u, &seed);
    sane_scales(s->gqe + gx->hb_g, INTER, rb2, GQ_TYPES[gx->hu].bytes);
    fill_codes(s->gqe + gx->hb_g + gx->hb_u, (size_t)gx->hb_d, &seed);
    sane_scales(s->gqe + gx->hb_g + gx->hb_u, HIDDEN, rb3, GQ_TYPES[gx->hd].bytes);
}
/* Build a model with `cap` slots (all gqe pre-allocated), `n_res` resident
 * experts published into slots 0..n_res-1, postnorm optional. */
static void setup_acquire(int cap, const int *resident_eids, int n_res, int postnorm) {
    memset(&M, 0, sizeof M);
    memset(slots, 0, sizeof slots);
    M.c.n_layers = 1; M.c.n_experts = EXPERTS; M.c.topk = TOPK;
    M.c.inter = INTER; M.c.hidden = HIDDEN; M.c.ehid = HIDDEN;
    M.c.post_eps = 1e-6f;
    M.gqx = calloc(1, sizeof *M.gqx);
    M.L = calloc(1, sizeof *M.L);
    M.cache = calloc(1, sizeof *M.cache);
    M.is_queued = calloc((size_t)EXPERTS, 1);
    M.is_pinned = calloc((size_t)EXPERTS, 1);
    M.cache[0].slots = slots;
    M.cache[0].cap = cap;
    M.cache[0].n = 0;
    M.cache[0].slot_by_expert = malloc((size_t)EXPERTS * sizeof(int));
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
    gqe_total = gx->hb_g + gx->hb_u + gx->hb_d;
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
    /* Pre-allocate every slot's gqe backing (so acquisition never allocates). */
    for (int i = 0; i < cap; i++) {
        slots[i].gqe = malloc((size_t)gqe_total);
        slots[i].eid = -1;
        slots[i].used = 0;
    }
    M.gqe_max = (size_t)gqe_total;
    /* Publish the resident experts into slots 0..n_res-1. */
    for (int i = 0; i < n_res; i++) {
        int e = resident_eids[i];
        Slot *s = &slots[i];
        s->eid = e;
        s->used = 100 + (uint64_t)i;
        M.cache[0].slot_by_expert[e] = i;
        fill_slot(&M, 0, e, s);
        M.cache[0].n = i + 1;
    }
    M.clock = 1000;
    g_q36_prefill_timing = &timing;
}
static void teardown_acquire(void) {
    for (int i = 0; i < MAX_CAP; i++) if (slots[i].gqe) { free(slots[i].gqe); slots[i].gqe = NULL; }
    free(M.gqx); free(M.L); free(M.cache[0].slot_by_expert); free(M.cache);
    free(M.is_queued); free(M.is_pinned);
    free(sg); free(su); free(sd); free(post);
}

/* ---- Experimental acquisition orchestrator (TEST-ONLY, isolated) ----
 * Acquires two experts through the canonical mechanism and computes the pair
 * with the existing qualified cooperative body (c31_expert_body), accumulating
 * A then B in canonical ascending order.  Mirrors c31_pair_attempt's compute
 * and release discipline but acquires a non-resident B instead of refusing. */
static Slot *acquire_or_hold(Model *m, int layer, int eid) {
    pthread_mutex_lock(&g_pilot_mx);
    Slot *hit = slot_indexed(m, layer, eid);
    pthread_mutex_unlock(&g_pilot_mx);
    if (hit) return expert_hold(m, layer, eid);   /* real canonical hit path */
    /* Non-resident: real expert_fetch miss-path cache logic with the
     * invariant disk read substituted by a deterministic fill. */
    LCache *lc = &m->cache[layer];
    Slot *s;
    pthread_mutex_lock(&g_pilot_mx);
    ehit_mark(m, layer, eid);
    m->miss++;
    if (lc->n < lc->cap) { s = &lc->slots[lc->n++]; }
    else {
        int lru = slot_victim(lc, layer, 0);
        if (lru < 0) lru = slot_victim(lc, layer, 1);
        if (lru < 0) {
            pthread_mutex_unlock(&g_pilot_mx);
            fprintf(stderr, "qual: layer %d: all %d expert slots held, none loading\n", layer, lc->n);
            exit(1);
        }
        s = &lc->slots[lru]; s->pinned = 0;
    }
    cache_hide(m, layer, s); s->used = ++m->clock;
    pthread_mutex_unlock(&g_pilot_mx);
    fill_slot(m, layer, eid, s);                  /* SUBSTITUTE for load_expert_merged */
    pthread_mutex_lock(&g_pilot_mx);
    cache_publish(m, layer, s, eid);
    s->pinned = m->is_pinned[layer * m->c.n_experts + eid];
    s->used = ++m->clock;
    slot_hold(s);
    pthread_mutex_unlock(&g_pilot_mx);
    return s;
}
static int acquire_compute_pair(Model *m, int layer, int e1, int e2,
                                const float *x, int n1, const int *tl1, const float *wt1,
                                int n2, const int *tl2, const float *wt2,
                                float *out, int D, int I) {
    const GqExp *gx = &m->gqx[layer];
    Slot *s1 = acquire_or_hold(m, layer, e1);     /* A secured first */
    Slot *s2 = acquire_or_hold(m, layer, e2);     /* B acquired; cannot evict held A */
    if (s1 == s2 || !slot_busy(s1) || !slot_busy(s2)) {
        if (s1 && s1 != s2) slot_release(s1);
        if (s2) slot_release(s2);
        return 0;
    }
    C31Scratch a = {0}, b = {0};
    if (!c31_scratch_alloc(&a, n1, D, I) || !c31_scratch_alloc(&b, n2, D, I)) {
        c31_scratch_free(&a); c31_scratch_free(&b);
        slot_release(s2); slot_release(s1);
        return 0;
    }
    int ok1 = c31_expert_body(m, layer, gx, s1, x, n1, tl1, &a, D, I);
    int ok2 = c31_expert_body(m, layer, gx, s2, x, n2, tl2, &b, D, I);
    if (ok1 && ok2) {
        for (int r = 0; r < n1; r++) {
            float *os = out + (int64_t)tl1[r] * D; const float *ys = a.Y + (int64_t)r * D; const float w = wt1[r];
            for (int d = 0; d < D; d++) os[d] += w * ys[d];
        }
        for (int r = 0; r < n2; r++) {
            float *os = out + (int64_t)tl2[r] * D; const float *ys = b.Y + (int64_t)r * D; const float w = wt2[r];
            for (int d = 0; d < D; d++) os[d] += w * ys[d];
        }
    }
    c31_scratch_free(&a); c31_scratch_free(&b);
    slot_release(s2); slot_release(s1);           /* conservation: both released */
    return ok1 && ok2;
}

/* ---- Fixture 1: two resident experts (real expert_hold hit path) ---- */
static void test_two_resident(void) {
    const int ids[2] = {5, 17};
    setup_acquire(4, ids, 2, 0);
    Slot *s1 = expert_hold(&M, 0, ids[0]);
    Slot *s2 = expert_hold(&M, 0, ids[1]);
    check(s1 && s2 && s1 != s2, "two_resident_distinct_slots");
    check(slot_busy(s1) && slot_busy(s2), "two_resident_both_held");
    /* A held slot must never be a victim while B is acquired. */
    check(slot_victim(&M.cache[0], 0, 0) != (int)(s1 - slots), "held_A_not_victim");
    check(slot_victim(&M.cache[0], 0, 1) != (int)(s1 - slots), "held_A_not_victim_pinned_fallback");
    slot_release(s2); slot_release(s1);
    check(!slot_busy(s1) && !slot_busy(s2), "two_resident_released");
    teardown_acquire();
}

/* ---- Fixture 2: one resident + one non-resident ---- */
static void test_one_resident(void) {
    const int ids[1] = {5};
    setup_acquire(4, ids, 1, 0);
    int A = 5, B = 17;
    Slot *s1 = expert_hold(&M, 0, A);             /* real hit */
    check(slot_busy(s1), "one_resident_A_held");
    Slot *s2 = acquire_or_hold(&M, 0, B);         /* miss path */
    check(s2 && s2 != s1, "one_resident_B_distinct_slot");
    check(slot_busy(s2), "one_resident_B_held");
    check(M.cache[0].slot_by_expert[B] == (int)(s2 - slots), "one_resident_B_published");
    /* A still resident and protected after B's acquisition evicted a victim. */
    check(M.cache[0].slot_by_expert[A] == (int)(s1 - slots), "one_resident_A_still_indexed");
    check(slot_busy(s1), "one_resident_A_still_held");
    check(slot_victim(&M.cache[0], 0, 0) != (int)(s1 - slots), "one_resident_A_not_victim");
    slot_release(s2); slot_release(s1);
    check(!slot_busy(s1) && !slot_busy(s2), "one_resident_released");
    teardown_acquire();
}

/* ---- Fixture 3: two non-resident experts ---- */
static void test_two_nonresident(void) {
    setup_acquire(4, NULL, 0, 0);
    int A = 5, B = 17;
    Slot *s1 = acquire_or_hold(&M, 0, A);         /* A acquired first */
    check(slot_busy(s1), "two_nonresident_A_held");
    int victim_before = -1;
    /* With A held, B's acquisition must skip A's slot as victim. */
    victim_before = slot_victim(&M.cache[0], 0, 0);
    check(victim_before != (int)(s1 - slots), "two_nonresident_A_not_victim_before_B");
    Slot *s2 = acquire_or_hold(&M, 0, B);
    check(s2 && s2 != s1, "two_nonresident_B_distinct");
    check(slot_busy(s2), "two_nonresident_B_held");
    check(M.cache[0].slot_by_expert[A] == (int)(s1 - slots), "two_nonresident_A_indexed");
    check(M.cache[0].slot_by_expert[B] == (int)(s2 - slots), "two_nonresident_B_indexed");
    slot_release(s2); slot_release(s1);
    check(!slot_busy(s1) && !slot_busy(s2), "two_nonresident_released");
    teardown_acquire();
}

/* ---- Fixture 4: insufficient cache capacity ---- */
static void test_insufficient_cap(void) {
    /* cap=1: cannot hold two distinct experts. A occupies the only slot;
     * B's acquisition finds no victim (A held) -> canonical all-held abort. */
    const int ids[1] = {5};
    setup_acquire(1, ids, 1, 0);
    int A = 5, B = 17;
    Slot *s1 = expert_hold(&M, 0, A);
    check(slot_busy(s1), "cap1_A_held");
    check(slot_victim(&M.cache[0], 0, 0) == -1, "cap1_no_victim_with_A_held");
    check(slot_victim(&M.cache[0], 0, 1) == -1, "cap1_no_victim_pinned_fallback");
    slot_release(s1);
    teardown_acquire();
    /* cap=2, A and C held, fetch B -> all busy, nothing loading -> exit(1). */
    setup_acquire(2, NULL, 0, 0);
    const int ac[2] = {5, 9};
    /* publish A->slot0, C->slot1 manually and hold both */
    M.cache[0].slot_by_expert[ac[0]] = 0; slots[0].eid = ac[0]; fill_slot(&M, 0, ac[0], &slots[0]); M.cache[0].n = 1;
    M.cache[0].slot_by_expert[ac[1]] = 1; slots[1].eid = ac[1]; fill_slot(&M, 0, ac[1], &slots[1]); M.cache[0].n = 2;
    slot_hold(&slots[0]); slot_hold(&slots[1]);
    fflush(NULL);   /* child must not re-flush the parent's buffered stdout */
    pid_t pid = fork();
    if (pid == 0) {
        Slot *s; expert_fetch(&M, 0, 17, &s, 1);  /* B non-resident -> abort */
        _exit(0);
    }
    int status = 0; waitpid(pid, &status, 0);
    check(WIFEXITED(status) && WEXITSTATUS(status) == 1, "cap2_all_held_abort_exit1");
    teardown_acquire();
}

/* ---- Fixture 5: queued / in-flight expert (real expert_fetch wait branch) ---- */
typedef struct { Model *m; int layer, eid, slot; } pub_arg;
static void *publisher(void *p) {
    pub_arg *a = (pub_arg *)p;
    usleep(60 * 1000);
    /* Simulate pilot_realload's load+publish for a pre-allocated slot.
     * Production accounts the slot before loading (s = &lc->slots[lc->n++],
     * or a victim already within n): without that, slot_indexed rejects the
     * published slot (index >= n) and the waiter falls through to the real
     * miss path.  Account it the same way here. */
    Slot *s = &a->m->cache[a->layer].slots[a->slot];
    pthread_mutex_lock(&g_pilot_mx);
    if (a->slot >= a->m->cache[a->layer].n) a->m->cache[a->layer].n = a->slot + 1;
    cache_hide(a->m, a->layer, s);
    s->used = ++a->m->clock;
    pthread_mutex_unlock(&g_pilot_mx);
    fill_slot(a->m, a->layer, a->eid, s);   /* SUBSTITUTE for load_expert_merged */
    pthread_mutex_lock(&g_pilot_mx);
    cache_publish(a->m, a->layer, s, a->eid);
    s->used = ++a->m->clock;
    a->m->is_queued[a->layer * a->m->c.n_experts + a->eid] = 0;
    pthread_mutex_unlock(&g_pilot_mx);
    return NULL;
}
static void test_queued(void) {
    const int ids[1] = {5};
    setup_acquire(3, ids, 1, 0);
    int A = 5, B = 17;
    M.cache[0].n = 1;                       /* A in slot0; slot1 free for B */
    M.is_queued[0 * EXPERTS + B] = 1;       /* B queued (PILOT loading) */
    pub_arg pa = {&M, 0, B, 1};
    pthread_t th; pthread_create(&th, NULL, publisher, &pa);
    double t0 = now_s();
    Slot *s2 = expert_hold(&M, 0, B);       /* real expert_fetch: waits on is_queued */
    double waited = now_s() - t0;
    pthread_join(th, NULL);
    check(s2 && slot_busy(s2), "queued_B_held_after_wait");
    check(waited >= 0.05, "queued_waited_for_publish");
    check(M.is_queued[0 * EXPERTS + B] == 0, "queued_cleared");
    check(M.cache[0].slot_by_expert[B] == (int)(s2 - slots), "queued_B_published");
    slot_release(s2);
    teardown_acquire();
    /* PILOT give-up: real pilot_realload with no victim clears is_queued. */
    setup_acquire(2, NULL, 0, 0);
    const int ac[2] = {5, 9};
    M.cache[0].slot_by_expert[ac[0]] = 0; slots[0].eid = ac[0]; fill_slot(&M, 0, ac[0], &slots[0]);
    M.cache[0].slot_by_expert[ac[1]] = 1; slots[1].eid = ac[1]; fill_slot(&M, 0, ac[1], &slots[1]);
    M.cache[0].n = 2;
    slot_hold(&slots[0]); slot_hold(&slots[1]);   /* all busy, no victim */
    M.is_queued[0 * EXPERTS + 17] = 1;
    pilot_realload(&M, 0, 17);                  /* real: gives up, clears queued */
    check(M.is_queued[0 * EXPERTS + 17] == 0, "pilot_giveup_cleared_queued");
    check(M.cache[0].slot_by_expert[17] == -1, "pilot_giveup_no_publish");
    slot_release(&slots[0]); slot_release(&slots[1]);
    teardown_acquire();
}

/* ---- Fixture 6: busy slot (in-flight promotion stand-in) ---- */
static void test_busy(void) {
    const int ids[2] = {5, 17};
    setup_acquire(4, ids, 2, 0);
    int B = 17;
    Slot *sb = &M.cache[0].slots[M.cache[0].slot_by_expert[B]];
    slot_hold(sb);                              /* simulate an in-flight holder */
    check(slot_busy(sb), "busy_slot_marked");
    check(slot_victim(&M.cache[0], 0, 0) != (int)(sb - slots), "busy_not_victim");
    Slot *s2 = expert_hold(&M, 0, B);           /* hit path holds a busy slot */
    check(s2 == sb, "busy_hit_same_slot");
    check(sb->busy == 2, "busy_count_two");
    slot_release(s2);                           /* back to the in-flight holder */
    check(sb->busy == 1, "busy_count_back_to_one");
    slot_release(sb);
    check(sb->busy == 0, "busy_released");
    teardown_acquire();
}

/* ---- Fixture 9: hold/release conservation + accounting ---- */
static void test_conservation(void) {
    const int ids[1] = {5};
    setup_acquire(4, ids, 1, 0);
    int A = 5, B = 17;
    unsigned long long clock0 = M.clock;
    Slot *s1 = acquire_or_hold(&M, 0, A);
    Slot *s2 = acquire_or_hold(&M, 0, B);
    check(s1->busy == 1 && s2->busy == 1, "conservation_both_held_once");
    check(M.clock > clock0, "conservation_recency_advanced");
    check(M.ehit && M.ehit[0][A] && M.ehit[0][B], "conservation_ehit_marked");
    check(M.cache[0].slot_by_expert[A] >= 0 && M.cache[0].slot_by_expert[B] >= 0, "conservation_indexed");
    slot_release(s2); slot_release(s1);
    check(s1->busy == 0 && s2->busy == 0, "conservation_released_to_zero");
    /* index still consistent after release (resident, not evicted) */
    check(M.cache[0].slot_by_expert[A] == (int)(s1 - slots), "conservation_A_index_stable");
    check(M.cache[0].slot_by_expert[B] == (int)(s2 - slots), "conservation_B_index_stable");
    teardown_acquire();
}

/* ---- Fixture 10: canonical output + accounting (orchestrator vs canonical) ---- */
static void make_input(float *x, int rows) {
    uint32_t seed = 7733881;
    for (int i = 0; i < rows * HIDDEN; i++)
        x[i] = (float)(rng_next(&seed) % 2001) * 0.0005f - 0.5f;
}
static void test_output_identity(void) {
    int A = 5, B = 17, D = HIDDEN, I = INTER;
    static int idx[ROWS * TOPK]; static float val[ROWS * TOPK];
    memset(idx, -1, sizeof idx);
    for (int r = 0; r < ROWS; r++) {
        idx[r * TOPK + 0] = A; val[r * TOPK + 0] = 0.3f + 0.01f * r;
        idx[r * TOPK + 1] = B; val[r * TOPK + 1] = 0.5f + 0.01f * r;
    }
    float *x = malloc((size_t)ROWS * D * sizeof(float));
    make_input(x, ROWS);
    /* Canonical reference: both resident, C31 pairing disabled. */
    unsetenv("COLI_C31_DRY");
    const int both[2] = {A, B};
    setup_acquire(4, both, 2, 1);
    float *ref = calloc((size_t)ROWS * D, sizeof(float));
    moe_gq_run(&M, 0, x, ROWS, ref, idx, val);
    teardown_acquire();
    /* Experimental: A resident, B non-resident, orchestrator acquires B. */
    const int onlyA[1] = {A};
    setup_acquire(4, onlyA, 1, 1);
    /* Build the canonical grouping (cnt/tok/wt) for the pair. */
    int cnt[EXPERTS + 1]; memset(cnt, 0, sizeof cnt);
    for (int r = 0; r < ROWS * TOPK; r++) if (idx[r] >= 0) cnt[idx[r] + 1]++;
    for (int e = 0; e < EXPERTS; e++) cnt[e + 1] += cnt[e];
    int *tok = malloc((size_t)ROWS * TOPK * sizeof(int));
    float *wt = malloc((size_t)ROWS * TOPK * sizeof(float));
    int *fill = malloc((size_t)EXPERTS * sizeof(int)); memcpy(fill, cnt, (size_t)EXPERTS * sizeof(int));
    for (int r = 0; r < ROWS * TOPK; r++) if (idx[r] >= 0) { int p = fill[idx[r]]++; tok[p] = r / TOPK; wt[p] = val[r]; }
    free(fill);
    int n1 = cnt[A + 1] - cnt[A], n2 = cnt[B + 1] - cnt[B];
    const int *tl1 = tok + cnt[A]; const float *wl1 = wt + cnt[A];
    const int *tl2 = tok + cnt[B]; const float *wl2 = wt + cnt[B];
    check(n1 == ROWS && n2 == ROWS, "output_pair_widths");
    float *out = calloc((size_t)ROWS * D, sizeof(float));
    int ok = acquire_compute_pair(&M, 0, A, B, x, n1, tl1, wl1, n2, tl2, wl2, out, D, I);
    check(ok, "output_orchestrator_completed");
    int finite = 1;
    for (int i = 0; i < ROWS * D; i++) if (!isfinite(out[i])) finite = 0;
    check(finite, "output_finite");
    check(memcmp(out, ref, (size_t)ROWS * D * sizeof(float)) == 0, "output_byte_identical_to_canonical");
    /* Accounting: both published, both released, recency advanced. */
    int sa = M.cache[0].slot_by_expert[A], sb = M.cache[0].slot_by_expert[B];
    check(sa >= 0 && sb >= 0 && sa != sb, "output_both_indexed_distinct");
    check(slots[sa].busy == 0 && slots[sb].busy == 0, "output_both_released");
    check(M.ehit && M.ehit[0][A] && M.ehit[0][B], "output_ehit_marked");
    free(x); free(ref); free(out); free(tok); free(wt);
    teardown_acquire();
}

int main(int argc, char **argv) {
    const char *only = argc > 1 ? argv[1] : NULL;
    printf("{\"kind\":\"c31_acquire_qualification\",\"baseline\":\"5d2aba0b\"}\n");
    if (!only || !strcmp(only, "two_resident"))     test_two_resident();
    if (!only || !strcmp(only, "one_resident"))     test_one_resident();
    if (!only || !strcmp(only, "two_nonresident"))  test_two_nonresident();
    if (!only || !strcmp(only, "insufficient_cap")) test_insufficient_cap();
    if (!only || !strcmp(only, "queued"))           test_queued();
    if (!only || !strcmp(only, "busy"))             test_busy();
    if (!only || !strcmp(only, "conservation"))     test_conservation();
    if (!only || !strcmp(only, "output_identity"))  test_output_identity();
    printf("{\"kind\":\"summary\",\"failures\":%d}\n", failures);
    return failures ? 1 : 0;
}