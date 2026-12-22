/* Actual routed expert call sites, safely provisioned synthetic quantized data.
 * No model loader, model weight file, inference request, service or GPU.
 * Run in fresh processes: grouped | specialized | fallback | idot | generic.
 * Each process compares observation-disabled and enabled numerical outputs.
 */
#define main qwen36_main_unused
#include "../qwen36.c"
#undef main
#include <assert.h>

enum { TD = 256, TI = 256, TE = 4, TK = 2, TS = 65 };
static unsigned char gate[32768], up[32768], down[32768];
static Slot slots[TE];
static int index_by_expert[TE];
static Layer layers[2];
static GqExp gx[2];
static LCache caches[2];
static float x[TS * TD], baseline[TS * TD], observed[TS * TD];
static int routes[TS * TK];
static float weights[TS * TK];      /* float, not the previous attempt's int[] */
static Model model;

static void setup(void) {
    int64_t rb2 = gq_row_bytes(GQ_IQ2_XXS, TD), rb3 = gq_row_bytes(GQ_IQ3_XXS, TI);
    assert(rb2 > 0 && rb3 > 0 && rb2 * TI <= sizeof gate && rb3 * TD <= sizeof down);
    for (int o = 0; o < TI; o++) {
        gate[o * rb2 + 1] = up[o * rb2 + 1] = 0x20;
        for (int b = 2; b < rb2; b++) {
            gate[o * rb2 + b] = (unsigned char)(o + b);
            up[o * rb2 + b] = (unsigned char)(o * 3 + b);
        }
    }
    for (int o = 0; o < TD; o++) {
        down[o * rb3 + 1] = 0x20;
        for (int b = 2; b < rb3; b++) down[o * rb3 + b] = (unsigned char)(o + 2 * b);
    }
    for (int e = 0; e < TE; e++) {
        slots[e] = (Slot){.eid=e, .zcg=gate, .zcu=up, .zcd=down};
        index_by_expert[e] = e;
    }
    for (int l = 0; l < 2; l++) {
        gx[l] = (GqExp){.hg=GQ_IQ2_XXS, .hu=GQ_IQ2_XXS, .hd=GQ_IQ3_XXS,
            .tg=GQ_IQ2_XXS, .tu=GQ_IQ2_XXS, .td=GQ_IQ3_XXS,
            .hb_g=rb2*TI, .hb_u=rb2*TI, .hb_d=rb3*TD};
        caches[l] = (LCache){.slots=slots, .slot_by_expert=index_by_expert, .n=TE, .cap=TK};
    }
    model.c = (Cfg){.hidden=TD, .inter=TI, .n_layers=2, .n_experts=TE, .topk=TK};
    model.gqx = gx; model.L = layers; model.cache = caches;
    for (int i = 0; i < TS * TD; i++) x[i] = (float)((i % 31) - 15) * 0.01f;
}
static void run(int S, int phase, int negative, int enabled) {
    memset(observed, 0, sizeof observed);
    for (int r = 0; r < S; r++) {
        routes[2*r] = 0; routes[2*r+1] = negative ? -1 : 1;
        weights[2*r] = 0.6f; weights[2*r+1] = 0.4f;
    }
    if (enabled) { edo_set_phase(phase); edo_forward(S); }
    for (int l = 0; l < 2; l++) {
        moe_gq_run(&model, l, x, S, observed, routes, weights);
        for (int e = 0; e < TE; e++) assert(!slots[e].busy);
    }
    if (enabled) edo_forward_end(1);
}
static void free_synth(void) {
    if (model.ehit) {
        for (int l = 0; l < 2; l++) free(model.ehit[l]);
        free(model.ehit);
    }
    for (int e = 0; e < TE; e++) { free(slots[e].gi8); free(slots[e].rgi8); }
}
int main(int argc, char **argv) {
    assert(argc == 2);
    const char *mode = argv[1];
    int grouped = !strcmp(mode, "grouped"), fallback = !strcmp(mode, "fallback");
    int idot = !strcmp(mode, "idot"), generic = !strcmp(mode, "generic");
    if (grouped || idot) setenv("GQ_NODECODE", "1", 1);
    else unsetenv("GQ_NODECODE");
    if (idot) setenv("Q36_EXP_I8", "1", 1); else unsetenv("Q36_EXP_I8");
    if (generic) setenv("GQ_EXACT", "1", 1); else unsetenv("GQ_EXACT");
    setup();
    g_gguf = 1;   /* synthetic in-memory GQ container mode; no loader or file */
    if (fallback) for (int l = 0; l < 2; l++) caches[l].cap = 1; /* decode declines */
    int S = grouped || generic ? 6 : idot ? 2 : 1;
    int ph = S > 1 ? EDO_PREFILL : EDO_DECODE;
    unsetenv("COLI_EXPERT_DEMAND_OBS"); edo_init();
    edo_state before = g_edo;
    run(S, ph, 0, 0);
    memcpy(baseline, observed, (size_t)S * TD * sizeof(float));
    assert(!memcmp(&before, &g_edo, sizeof g_edo));
    setenv("COLI_EXPERT_DEMAND_OBS", "1", 1); edo_init();
    q36_edo_begin(&model);
    run(S, ph, 0, 1); edo_validate();
    assert(!g_edo.errors);
    assert(!memcmp(baseline, observed, (size_t)S * TD * sizeof(float)));
    int nonzero = 0;
    for (int i = 0; i < S * TD; i++) { assert(isfinite(observed[i])); nonzero |= observed[i] != 0; }
    assert(nonzero);  /* not a zero-output noninterference test */
    edo_phase *p = &g_edo.ph[ph];
    assert(p->forwards == 1 && p->calls == 2 && p->layer_calls[1] == 1);
    assert(p->demand.rows == (uint64_t)S * TK * 2 && p->demand.hist[S] == 4);
    int path = S > 1 ? EDO_GROUPED : fallback ? EDO_FALLBACK : EDO_SPECIALIZED;
    assert(p->paths[path] == 2);
    assert(g_edo.shapes[0].key.path == path && g_edo.shapes[0].key.D == TD);
    assert(g_edo.shapes[0].key.cpu_branch == (idot ? EDO_CPU_IDOT :
        generic ? EDO_CPU_GENERIC : path == EDO_SPECIALIZED ? EDO_CPU_SPECIALIZED : EDO_CPU_PAIR));
    if (path != EDO_SPECIALIZED) assert(p->empty_groups == 4);
    puts("PASS disabled byte-unchanged; enabled numerical byte equality; finite nonzero outputs");
    puts("PASS real routed-call rows, layer/forward distinction, actual path and shape labels");
    edo_report(mode);

    if (grouped) {
        /* Same process, independent request; 65-row overflow group and negative routes. */
        q36_edo_begin(&model);
        run(65, EDO_PREFILL, 1, 1); edo_validate();
        assert(!g_edo.errors && g_edo.ph[0].valid_pairs == 130 &&
            g_edo.ph[0].excluded_pairs == 130 && g_edo.ph[0].demand.hist[65] == 2 &&
            g_edo.ph[0].demand.overflow_rows == 130);
        edo_report("overflow_request");
        q36_edo_begin(&model);
        q36_perf_phase(Q36_PERF_VERIFY); /* actual engine phase setter */
        run(8, EDO_VERIFY, 0, 1); edo_validate();
        assert(!g_edo.errors && g_edo.ph[EDO_VERIFY].demand.hist[8] == 4 &&
            g_edo.ph[0].calls == 0 && g_edo.ph[1].calls == 0);
        edo_report("verify_request");
        q36_edo_begin(&model);
        run(1, EDO_PREFILL, 1, 1); edo_validate();
        assert(!g_edo.errors && g_edo.ph[0].paths[EDO_FORCED] == 2 &&
            g_edo.ph[EDO_DECODE].calls == 0); /* one-row prefill != decode */
        edo_report("one_row_prefill");
        puts("PASS real >64 rows, negative routes, verify phase, one-row prefill, request isolation");
        g_q36_mux_slots = 2;
        q36_edo_begin(&model);
        assert(!g_edo_active && (g_edo.errors & EDO_UNSUPPORTED));
        edo_report("unsupported_mux_fixture");
        g_q36_mux_slots = 1;
        g_q36_mtp.on = 1;
        q36_edo_begin(&model);
        assert(!g_edo_active && (g_edo.errors & EDO_UNSUPPORTED));
        edo_report("unsupported_mtp_fixture");
        g_q36_mtp.on = 0;
        puts("PASS actual request entry refuses multiplexed/MTP scope without cross-request data");
    }
    printf("PASS static storage bytes=%zu\n", sizeof g_edo);
    free_synth();
    return 0;
}
