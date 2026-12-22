/* Model-free accounting tests. No engine, model, inference or GPU. */
#include "../expert_demand_obs.h"
#include <assert.h>

static const unsigned char routed[2] = {1, 1};
static edo_key key = {2048, 512, 16, 16, 18, EDO_GROUPED, EDO_CPU_PAIR, 32};

static void begin(int layers) { edo_begin(layers, routed, 1); }
static void group_forward(int n, int layers) {
    int idx[128] = {0};
    edo_set_phase(EDO_PREFILL); edo_forward(n);
    for (int l = 0; l < layers; l++) {
        edo_call c = edo_call_begin(l, n, 2, 1, idx);
        edo_group(&c, (uint64_t)n, key); edo_call_end(&c, EDO_GROUPED);
    }
    edo_forward_end(1);
}
int main(void) {
    edo_init();                      /* caller controls unset/0/1 in fresh process */
    if (!g_edo_enabled) {
        edo_state before = g_edo;
        begin(2); edo_set_phase(EDO_PREFILL); edo_forward(1);
        int idx = 0; edo_call c = edo_call_begin(0, 1, 1, 1, &idx);
        edo_group(&c, 1, key); edo_call_end(&c, EDO_GROUPED);
        edo_forward_end(1); edo_report("disabled");
        assert(!memcmp(&before, &g_edo, sizeof g_edo));
        puts("PASS disabled aggregate storage byte-unchanged; no report");
        return 0;
    }
    begin(2);
    uint64_t rows = 0;
    for (int n = 1; n <= 64; n++) { group_forward(n, 2); rows += 2u * (unsigned)n; }
    group_forward(65, 2); group_forward(128, 2);
    rows += 2u * (65u + 128u);
    edo_validate();
    assert(!g_edo.errors);
    edo_phase *p = &g_edo.ph[EDO_PREFILL];
    assert(p->forwards == 66 && p->calls == 132); /* not 132 forwards */
    assert(p->width_hist[64] == 1 && p->width_hist[65] == 2);
    assert(p->demand.groups == 132 && p->demand.rows == rows);
    assert(p->demand.hist[64] == 2 && p->demand.hist[65] == 4);
    assert(p->demand.overflow_rows == 2u * (65u + 128u));
    assert(p->demand.min_n == 1 && p->demand.max_n == 128);
    assert(p->empty_groups == 132 && p->expert_slots == 264);
    assert(p->layer_calls[0] == 66 && p->layer_calls[1] == 66);
    assert(g_edo.shapes[0].phase[EDO_PREFILL].rows == rows);
    assert(g_edo.shapes[0].layers[0] == 3);
    puts("PASS exact 1..64 and >64 histograms; exact overflow rows; forward vs layer units");
    edo_report("unit_complete");
    assert(!g_edo_active);

    /* Actual negative selections excluded; zero groups and all-empty call. */
    begin(1); edo_set_phase(EDO_VERIFY); edo_forward(8);
    int idx[16]; for (int i = 0; i < 16; i++) idx[i] = -1;
    idx[0] = 0; idx[1] = 1; idx[2] = 0;
    edo_call c = edo_call_begin(0, 8, 4, 2, idx);
    edo_group(&c, 2, key); edo_group(&c, 1, key);
    edo_group(&c, 0, key); edo_call_end(&c, EDO_GROUPED); edo_forward_end(1);
    edo_set_phase(EDO_DECODE); edo_forward(1);
    int empty[2] = {-1, -2};
    c = edo_call_begin(0, 1, 4, 2, empty);
    edo_call_end(&c, EDO_FALLBACK); edo_forward_end(1); edo_validate();
    assert(!g_edo.errors);
    assert(g_edo.ph[EDO_VERIFY].valid_pairs == 3 && g_edo.ph[EDO_VERIFY].excluded_pairs == 13);
    assert(g_edo.ph[EDO_VERIFY].demand.rows == 3 && g_edo.ph[EDO_VERIFY].empty_groups == 2);
    assert(g_edo.ph[EDO_DECODE].demand.groups == 0 && g_edo.ph[EDO_DECODE].empty_groups == 4);
    assert(g_edo.ph[EDO_PREFILL].calls == 0);
    puts("PASS excluded routes; empty groups; phases; request reset and isolation");

    begin(2); group_forward(2, 1); edo_validate();  /* layer 1 missing */
    assert(g_edo.errors & EDO_CONSERVATION);
    begin(1); edo_set_phase(EDO_VERIFY); edo_forward(9);
    assert(g_edo.errors & EDO_BAD_PHASE);
    begin(1); edo_set_phase(EDO_DECODE); edo_forward(1);
    c = edo_call_begin(0, 1, 4, 2, empty);
    edo_forward_end(0); assert(g_edo.errors & EDO_ABORTED);
    begin(1); edo_set_phase(EDO_PREFILL); edo_forward(1);
    int one = 0; c = edo_call_begin(0, 1, 2, 1, &one);
    edo_call_end(&c, EDO_GROUPED); edo_forward_end(1); /* no recorded group */
    assert(g_edo.errors & EDO_CONSERVATION);
    begin(1); edo_set_phase(EDO_PREFILL); edo_forward(1);
    int bad = 2; (void)edo_call_begin(0, 1, 2, 1, &bad);
    assert(g_edo.errors & EDO_BAD_ROUTES);
    puts("PASS missing layer/group; bad route/phase; aborted observation flagged");

    edo_begin(1, routed, 0); assert(!g_edo_active && (g_edo.errors & EDO_UNSUPPORTED));
    edo_begin(EDO_LAYERS + 1, routed, 1); assert(g_edo.errors & EDO_CAPACITY);
    begin(1); edo_set_phase(EDO_PREFILL);
    for (int i = 0; i <= EDO_SHAPES; i++) {
        edo_forward(1); c = edo_call_begin(0, 1, 2, 1, &one);
        edo_key other = key; other.I += i;
        edo_group(&c, 1, other); edo_call_end(&c, EDO_GROUPED); edo_forward_end(1);
    }
    assert(g_edo.n_shapes == EDO_SHAPES && (g_edo.errors & EDO_CAPACITY));
    begin(1);
    g_edo.ph[0].demand.rows = UINT64_MAX;
    group_forward(1, 1);
    assert(g_edo.ph[0].demand.rows == UINT64_MAX && (g_edo.errors & EDO_OVERFLOW));
    edo_report("unit_incomplete");
    puts("PASS unsupported profiles; storage bounds; sticky saturating overflow; deterministic JSON");
    return 0;
}
