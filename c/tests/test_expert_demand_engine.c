/* PRE-C31-12A — integrated, model-free qualification of the opt-in observer
 * call sites in the real qwen36.c moe_gq_run() / moe_gq_decode() paths.
 * Synthetic quantized bytes (zero codes, f16 scale head 00 20) only; no
 * GGUF/model load, no Metal, no service, no inference request.
 * Build: cc -O2 -mcpu=native -Xpreprocessor -fopenmp test_expert_demand_engine.c
 *        ../qwen36_tier.c -lomp -framework Accelerate -lm */
#define main qwen36_main_unused
#include "../qwen36.c"
#undef main
#include <stdio.h>

static int fails = 0;
#define CHECK(c, name) do { if (c) printf("PASS %s\n", name); \
    else { printf("FAIL %s\n", name); fails++; } } while (0)

#define D 256
#define I 256
#define E 4
#define K 2
#define NPAGES 32768

static uint8_t wg[NPAGES], wu[NPAGES], wd[NPAGES];
static Slot slots[E];
static int idx_by_e[E];
static LCache cache;
static GqExp gx;
static Model m;
static Layer layers[1];

static void init_synth(void) {
    memset(&m, 0, sizeof m); memset(&gx, 0, sizeof gx);
    memset(wg, 0, sizeof wg); memset(wu, 0, sizeof wu); memset(wd, 0, sizeof wd);
    /* bounded synthetic IQ2/IQ3 quantized bytes: zero codes, sane f16 scales */
    int64_t rb2 = gq_row_bytes(GQ_IQ2_XXS, D), rb3 = gq_row_bytes(GQ_IQ3_XXS, I);
    for (int o = 0; o < I; o++) { wg[o * rb2] = 0x00; wg[o * rb2 + 1] = 0x20;
                                  wu[o * rb2] = 0x00; wu[o * rb2 + 1] = 0x20; }
    for (int o = 0; o < D; o++) { wd[o * rb3] = 0x00; wd[o * rb3 + 1] = 0x20; }
    gx.hg = GQ_IQ2_XXS; gx.hu = GQ_IQ2_XXS; gx.hd = GQ_IQ3_XXS;
    gx.hb_g = rb2 * I; gx.hb_u = rb2 * I; gx.hb_d = rb3 * D;
    for (int e = 0; e < E; e++) {
        slots[e] = (Slot){ .eid = e, .zcg = wg, .zcu = wu, .zcd = wd };
        idx_by_e[e] = e;
    }
    cache = (LCache){ .slots = slots, .slot_by_expert = idx_by_e, .n = E, .cap = K };
    m.c = (Cfg){ .hidden = D, .inter = I, .n_experts = E, .topk = K, .n_layers = 1 };
    m.gqx = &gx; m.cache = &cache; m.L = layers;
}

static uint64_t weighted_exact(const edo_phase *p) {
    uint64_t s = 0;
    for (int b = 1; b <= 64; b++) s += (uint64_t)b * p->hist[b];
    return s;
}
static int conserved(const edo_phase *p) {
    return p->total_rows == p->valid_pairs
        && weighted_exact(p) == p->total_rows
        && p->hist[EDO_HIST_N - 1] == 0;
}

int main(int argc, char **argv) {
    int spec_only = argc > 1 && !strcmp(argv[1], "spec");
    if (!spec_only) setenv("GQ_NODECODE", "1", 1);  /* cache nodec=1 for this process */
    init_synth();
    float x[8 * D] = {0}, out[8 * D] = {0};
    for (int i = 0; i < 8 * D; i++) x[i] = (float)((i % 7) + 1) * 0.01f;

    int i1[K] = {0, 1}; float v1[K] = {0.6f, 0.4f};
    if (spec_only) {
        /* Specialized single-token decode in a fresh process (nodec unset) */
        setenv("COLI_EXPERT_DEMAND_OBS", "1", 1);
        g_edo_init = 1;
        g_q36_e1_phase = E1_PHASE_DECODE;
        edo_reset();
        int dec_ok = moe_gq_decode(&m, 0, x, out, i1, v1);
        const edo_phase *dc = &g_edo.ph[E1_PHASE_DECODE - 1];
        CHECK(dec_ok == 0 && dc->calls == 1 && dc->groups == 2
              && dc->hist[1] == 2 && dc->total_rows == 2
              && dc->path[EDO_PATH_SPEC_DECODE] == 1
              && dc->path[EDO_PATH_GENERIC_DECODE_FALLBACK] == 0 && conserved(dc),
              "specialized_decode_label_and_rows");
        CHECK(!edo_on() || g_edo.ph[E1_PHASE_PREFILL - 1].calls == 0,
              "spec_process_phase_isolation");
        edo_report("integrated_spec");
        printf(fails ? "ENGINE-DEMAND QUAL FAIL %d\n" : "ENGINE-DEMAND QUAL PASS\n", fails);
        return fails ? 1 : 0;
    }
    /* 1. Disabled default: strict no-op on real grouped call */
    unsetenv("COLI_EXPERT_DEMAND_OBS");
    g_edo_init = -1;
    int idx[8 * K], val[8 * K];
    for (int s = 0; s < 6; s++) { idx[s * K] = s & 1; idx[s * K + 1] = (s & 1) ^ 1;
                                  val[s * K] = 0.6f; val[s * K + 1] = 0.4f; }
    g_q36_e1_phase = E1_PHASE_PREFILL;
    Q36PrefillTiming timing = {0};
    g_q36_prefill_timing = &timing;
    moe_gq_run(&m, 0, x, 6, out, idx, val);
    CHECK(!edo_on() && g_edo.ph[0].calls == 0 && g_edo.ph[0].groups == 0,
          "engine_disabled_strict_noop");

    /* 2. Enabled: phase-separated grouped calls with conservation */
    setenv("COLI_EXPERT_DEMAND_OBS", "1", 1);
    g_edo_init = 1;   /* qualification hook for cached opt-in read */
    edo_reset();
    moe_gq_run(&m, 0, x, 6, out, idx, val);
    const edo_phase *pf = &g_edo.ph[E1_PHASE_PREFILL - 1];
    CHECK(pf->calls == 1 && pf->groups == 2 && pf->empty_groups == 2,
          "prefill_group_and_empty_counts");
    CHECK(pf->total_rows == 12 && pf->hist[6] == 2 && pf->valid_pairs == 12
          && pf->invalid_pairs == 0 && conserved(pf), "prefill_grouped_rows_conserved");
    CHECK(pf->width_sum == 6 && pf->width_hist[6] == 1
          && pf->path[EDO_PATH_GROUPED_PREFILL] == 1
          && pf->shape[EDO_SHAPE_IQ2_GQ] == 1, "prefill_width_path_shape");

    /* Verify phase: S=8 (committed speculative verify width ceiling) */
    g_q36_prefill_timing = NULL;
    g_q36_e1_phase = E1_PHASE_VERIFY;
    int iv[8 * K], vv[8 * K];
    for (int s = 0; s < 8; s++) { iv[s * K] = 0; iv[s * K + 1] = 1;
                                  vv[s * K] = 0.5f; vv[s * K + 1] = 0.5f; }
    edo_reset();
    moe_gq_run(&m, 0, x, 8, out, iv, vv);
    const edo_phase *vf = &g_edo.ph[E1_PHASE_VERIFY - 1];
    CHECK(vf->calls == 1 && vf->groups == 2 && vf->empty_groups == 2
          && vf->total_rows == 16 && vf->hist[8] == 2 && conserved(vf),
          "verify_width8_grouped_rows");
    CHECK(vf->path[EDO_PATH_GROUPED_VERIFY] == 1 && pf->calls == 0,
          "verify_path_and_reset_isolation");

    /* Generic single-token fallback (GQ_NODECODE=1) */
    g_q36_e1_phase = E1_PHASE_DECODE;
    edo_reset();
    moe_gq_run(&m, 0, x, 1, out, i1, v1);
    const edo_phase *dc = &g_edo.ph[E1_PHASE_DECODE - 1];
    CHECK(dc->calls == 1 && dc->groups == 2 && dc->total_rows == 2
          && dc->hist[1] == 2 && dc->path[EDO_PATH_NODECODE_GROUPED] == 1
          && conserved(dc), "generic_nodecode_grouped_label");

    edo_report("integrated_grouped");
    printf(fails ? "ENGINE-DEMAND QUAL FAIL %d\n" : "ENGINE-DEMAND QUAL PASS\n", fails);
    return fails ? 1 : 0;
}
