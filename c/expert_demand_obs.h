/* PRE-C31-12A: request-local, opt-in CPU expert-demand aggregates.
 * Single engine thread only; no allocations, locks, atomics or expert-loop I/O.
 * Initialize once at startup. Disabled call sites do not touch this state.
 * Supported scope: serial chat/generate, CPU-only, MTP off. Other profiles
 * report incomplete, never a fabricated empty or CPU-grouped distribution.
 */
#ifndef COLI_EXPERT_DEMAND_OBS_H
#define COLI_EXPERT_DEMAND_OBS_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EDO_BUCKETS 66              /* indices 1..64 exact, 65 = >64 */
#define EDO_LAYERS 128
#define EDO_SHAPES 32
enum { EDO_PREFILL, EDO_DECODE, EDO_VERIFY, EDO_PHASES };
enum { EDO_SPECIALIZED, EDO_GROUPED, EDO_FALLBACK, EDO_FORCED, EDO_PATHS };
/* Observed caller branches, not a claim about an uninstrumented inner kernel.
 * PAIR means gq_matmul2_act gate/up + gq_matmul down. Down's internal
 * allocation-failure fallback is not distinguished by this observer. */
enum { EDO_CPU_PAIR, EDO_CPU_GENERIC, EDO_CPU_IDOT, EDO_CPU_SPECIALIZED };
enum {
    EDO_OVERFLOW = 1u, EDO_BAD_PHASE = 2u, EDO_BAD_SHAPE = 4u,
    EDO_CAPACITY = 8u, EDO_CONSERVATION = 16u, EDO_UNSUPPORTED = 32u,
    EDO_BAD_LIFECYCLE = 64u, EDO_ABORTED = 128u, EDO_BAD_ROUTES = 256u
};
typedef struct {
    uint64_t groups, rows, overflow_rows, min_n, max_n, hist[EDO_BUCKETS];
} edo_rows;
typedef struct {
    uint64_t forwards, forward_rows, width_hist[EDO_BUCKETS], min_S, max_S;
    uint64_t calls, slots, valid_pairs, excluded_pairs;
    uint64_t grouped_calls, expert_slots, empty_groups, paths[EDO_PATHS];
    uint64_t layer_calls[EDO_LAYERS];
    edo_rows demand;
} edo_phase;
typedef struct {
    int D, I, hg, hu, hd, path, cpu_branch, flags;
    /* flags: bit0 gate scale, bit1 up scale, bit2 down scale, bit3 postnorm,
     * bit4 interleaved weights, bit5 down integer-eligible. */
} edo_key;
typedef struct {
    edo_key key;
    edo_rows phase[EDO_PHASES];
    uint64_t layers[2];              /* public layer indices only, no expert ids */
} edo_shape;
typedef struct {
    uint32_t errors;
    int scope, collecting, phase, in_forward, S, n_layers, n_shapes;
    unsigned char routed[EDO_LAYERS], seen[EDO_LAYERS];
    edo_phase ph[EDO_PHASES];
    edo_shape shapes[EDO_SHAPES];
} edo_state;
typedef struct {
    int active, phase, layer, E;
    uint64_t valid, rows, groups;
} edo_call;

static edo_state g_edo;
static int g_edo_enabled, g_edo_active;

static void edo_init(void) {
    const char *e = getenv("COLI_EXPERT_DEMAND_OBS");
    g_edo_enabled = e && !strcmp(e, "1");
}
static void edo_add(uint64_t *p, uint64_t n) {
    if (n > UINT64_MAX - *p) {
        *p = UINT64_MAX;
        g_edo.errors |= EDO_OVERFLOW;
    } else *p += n;
}
static void edo_minmax(uint64_t *lo, uint64_t *hi, uint64_t n) {
    if (!*lo || n < *lo) *lo = n;
    if (n > *hi) *hi = n;
}
static unsigned edo_bucket(uint64_t n) { return n <= 64 ? (unsigned)n : 65; }
static void edo_rows_add(edo_rows *r, uint64_t n) {
    edo_add(&r->groups, 1); edo_add(&r->rows, n);
    edo_add(&r->hist[edo_bucket(n)], 1);
    if (n > 64) edo_add(&r->overflow_rows, n);
    edo_minmax(&r->min_n, &r->max_n, n);
}
static void edo_begin(int layers, const unsigned char *routed, int supported) {
    if (!g_edo_enabled) return;
    memset(&g_edo, 0, sizeof g_edo);
    g_edo.scope = 1; g_edo.phase = -1;
    g_edo_active = 0;
    if (!supported) g_edo.errors |= EDO_UNSUPPORTED;
    if (layers < 1 || layers > EDO_LAYERS || !routed)
        g_edo.errors |= EDO_CAPACITY;
    if (g_edo.errors) return;
    g_edo.n_layers = layers;
    memcpy(g_edo.routed, routed, (size_t)layers);
    g_edo.collecting = g_edo_active = 1;
}
static void edo_set_phase(int phase) {
    if (!g_edo_active) return;
    g_edo.phase = phase;
    if (phase < 0 || phase >= EDO_PHASES) g_edo.errors |= EDO_BAD_PHASE;
}
static void edo_forward_end(int completed) {
    if (!g_edo_active) return;
    if (!g_edo.in_forward) { g_edo.errors |= EDO_BAD_LIFECYCLE; return; }
    if (!completed) g_edo.errors |= EDO_ABORTED;
    for (int l = 0; l < g_edo.n_layers; l++)
        if (g_edo.routed[l] && !g_edo.seen[l]) g_edo.errors |= EDO_CONSERVATION;
    g_edo.in_forward = 0;
}
static void edo_forward(int S) {
    if (!g_edo_active) return;
    if (g_edo.in_forward) g_edo.errors |= EDO_BAD_LIFECYCLE;
    if (S < 1 || g_edo.phase < 0 || g_edo.phase >= EDO_PHASES ||
        (g_edo.phase == EDO_DECODE && S != 1) ||
        (g_edo.phase == EDO_VERIFY && (S < 2 || S > 8))) {
        g_edo.errors |= EDO_BAD_PHASE;
        return;
    }
    g_edo.in_forward = 1; g_edo.S = S;
    memset(g_edo.seen, 0, sizeof g_edo.seen);
    edo_phase *p = &g_edo.ph[g_edo.phase];
    edo_add(&p->forwards, 1); edo_add(&p->forward_rows, (uint64_t)S);
    edo_add(&p->width_hist[edo_bucket((uint64_t)S)], 1);
    edo_minmax(&p->min_S, &p->max_S, (uint64_t)S);
}
static edo_call edo_call_begin(int layer, int S, int E, int K, const int *idx) {
    edo_call c = {0};
    if (!g_edo_active) return c;
    if (!g_edo.in_forward || S != g_edo.S || layer < 0 ||
        layer >= g_edo.n_layers || !g_edo.routed[layer] || g_edo.seen[layer]) {
        g_edo.errors |= EDO_BAD_LIFECYCLE; return c;
    }
    if (E < 1 || K < 1 || !idx) { g_edo.errors |= EDO_BAD_ROUTES; return c; }
    c.active = 1; c.phase = g_edo.phase; c.layer = layer; c.E = E;
    uint64_t slots = (uint64_t)S * (uint64_t)K, excluded = 0;
    for (uint64_t r = 0; r < slots; r++) {
        if (idx[r] < 0) excluded++;
        else if (idx[r] < E) c.valid++;
        else g_edo.errors |= EDO_BAD_ROUTES;
    }
    edo_phase *p = &g_edo.ph[c.phase];
    edo_add(&p->slots, slots); edo_add(&p->valid_pairs, c.valid);
    edo_add(&p->excluded_pairs, excluded);
    return c;
}
static int edo_key_equal(edo_key a, edo_key b) {
    return a.D == b.D && a.I == b.I && a.hg == b.hg && a.hu == b.hu &&
        a.hd == b.hd && a.path == b.path && a.cpu_branch == b.cpu_branch &&
        a.flags == b.flags;
}
static void edo_group(edo_call *c, uint64_t n, edo_key key) {
    if (!c->active || !n) return;
    edo_add(&c->rows, n); edo_add(&c->groups, 1);
    edo_rows_add(&g_edo.ph[c->phase].demand, n);
    if (key.D < 1 || key.I < 1 || key.path < 0 || key.path >= EDO_PATHS ||
        key.cpu_branch < EDO_CPU_PAIR || key.cpu_branch > EDO_CPU_SPECIALIZED) {
        g_edo.errors |= EDO_BAD_SHAPE; return;
    }
    int i = 0;
    while (i < g_edo.n_shapes && !edo_key_equal(g_edo.shapes[i].key, key)) i++;
    if (i == EDO_SHAPES) { g_edo.errors |= EDO_CAPACITY; return; }
    if (i == g_edo.n_shapes) {
        g_edo.n_shapes++;
        g_edo.shapes[i].key = key;
    }
    edo_shape *s = &g_edo.shapes[i];
    s->layers[c->layer / 64] |= UINT64_C(1) << (c->layer % 64);
    edo_rows_add(&s->phase[c->phase], n);
}
static void edo_call_end(edo_call *c, int path) {
    if (!c->active) return;
    if (path < 0 || path >= EDO_PATHS) {
        g_edo.errors |= EDO_BAD_SHAPE; return;
    }
    edo_phase *p = &g_edo.ph[c->phase];
    edo_add(&p->calls, 1); edo_add(&p->paths[path], 1);
    edo_add(&p->layer_calls[c->layer], 1); g_edo.seen[c->layer] = 1;
    if (c->rows != c->valid) g_edo.errors |= EDO_CONSERVATION;
    if (path != EDO_SPECIALIZED) {
        edo_add(&p->grouped_calls, 1); edo_add(&p->expert_slots, (uint64_t)c->E);
        if (c->groups > (uint64_t)c->E) g_edo.errors |= EDO_CONSERVATION;
        else edo_add(&p->empty_groups, (uint64_t)c->E - c->groups);
    }
    c->active = 0;
}
static void edo_validate(void) {
    if (!g_edo.collecting) return;
    if (g_edo.in_forward) { g_edo.errors |= EDO_ABORTED; edo_forward_end(0); }
    for (int ph = 0; ph < EDO_PHASES; ph++) {
        edo_phase *p = &g_edo.ph[ph];
        if (p->demand.rows != p->valid_pairs ||
            p->valid_pairs > p->slots || p->excluded_pairs != p->slots - p->valid_pairs)
            g_edo.errors |= EDO_CONSERVATION;
        for (int l = 0; l < g_edo.n_layers; l++)
            if (g_edo.routed[l] && p->layer_calls[l] != p->forwards)
                g_edo.errors |= EDO_CONSERVATION;
    }
}
static void edo_print_hist(FILE *f, const uint64_t *h) {
    fputc('[', f);
    for (int i = 1; i <= 65; i++)
        fprintf(f, "%s%llu", i == 1 ? "" : ",", (unsigned long long)h[i]);
    fputc(']', f);
}
static void edo_print_rows(FILE *f, const edo_rows *r) {
    fprintf(f, "{\"groups\":%llu,\"rows\":%llu,\"overflow_rows\":%llu,"
        "\"min_n\":%llu,\"max_n\":%llu,\"hist\":",
        (unsigned long long)r->groups, (unsigned long long)r->rows,
        (unsigned long long)r->overflow_rows, (unsigned long long)r->min_n,
        (unsigned long long)r->max_n);
    edo_print_hist(f, r->hist); fputc('}', f);
}
/* Only fixed internal labels are accepted at call sites (no user content).
 * Request ordinal is supplied by the offline reader from serial line order;
 * no request ID, prompt, token, routing ID, weight or address is emitted. */
static void edo_report(const char *label) {
    if (!g_edo_enabled || !g_edo.scope) return;
    edo_validate();
    fprintf(stderr, "[expert-demand-obs] {\"schema\":2,\"scope\":\"%s\","
        "\"complete\":%s,\"errors\":%u,\"phase_names\":[\"prefill\",\"decode\",\"verify\"],"
        "\"path_names\":[\"specialized\",\"grouped\",\"fallback\",\"forced\"],"
        "\"cpu_branch_names\":[\"gq_pair_call\",\"gq_generic_call\",\"idot\",\"specialized\"],"
        "\"forward_width_unit\":\"main_trunk_forward\",\"phases\":[",
        label, g_edo.errors ? "false" : "true", g_edo.errors);
    for (int ph = 0; ph < EDO_PHASES; ph++) {
        const edo_phase *p = &g_edo.ph[ph];
        fprintf(stderr, "%s{\"forwards\":%llu,\"forward_rows\":%llu,"
            "\"min_S\":%llu,\"max_S\":%llu,\"width_hist\":", ph ? "," : "",
            (unsigned long long)p->forwards, (unsigned long long)p->forward_rows,
            (unsigned long long)p->min_S, (unsigned long long)p->max_S);
        edo_print_hist(stderr, p->width_hist);
        fprintf(stderr, ",\"calls\":%llu,\"slots\":%llu,\"valid_pairs\":%llu,"
            "\"excluded_pairs\":%llu,\"grouped_calls\":%llu,\"expert_slots\":%llu,"
            "\"empty_groups\":%llu,\"paths\":[%llu,%llu,%llu,%llu],\"demand\":",
            (unsigned long long)p->calls, (unsigned long long)p->slots,
            (unsigned long long)p->valid_pairs, (unsigned long long)p->excluded_pairs,
            (unsigned long long)p->grouped_calls, (unsigned long long)p->expert_slots,
            (unsigned long long)p->empty_groups, (unsigned long long)p->paths[0],
            (unsigned long long)p->paths[1], (unsigned long long)p->paths[2],
            (unsigned long long)p->paths[3]);
        edo_print_rows(stderr, &p->demand);
        fputs(",\"layer_calls\":[", stderr);
        for (int l = 0; l < g_edo.n_layers; l++)
            fprintf(stderr, "%s%llu", l ? "," : "", (unsigned long long)p->layer_calls[l]);
        fputs("]}", stderr);
    }
    fputs("],\"shapes\":[", stderr);
    for (int i = 0; i < g_edo.n_shapes; i++) {
        const edo_shape *s = &g_edo.shapes[i]; edo_key k = s->key;
        fprintf(stderr, "%s{\"D\":%d,\"I\":%d,\"types\":[%d,%d,%d],\"path\":%d,"
            "\"cpu_branch\":%d,\"flags\":%d,\"layer_bits\":[%llu,%llu],\"phases\":[",
            i ? "," : "", k.D, k.I, k.hg, k.hu, k.hd, k.path, k.cpu_branch, k.flags,
            (unsigned long long)s->layers[0], (unsigned long long)s->layers[1]);
        for (int ph = 0; ph < EDO_PHASES; ph++) {
            if (ph) fputc(',', stderr);
            edo_print_rows(stderr, &s->phase[ph]);
        }
        fputs("]}", stderr);
    }
    fputs("]}\n", stderr);
    g_edo.scope = 0; g_edo_active = 0;
}
#endif
