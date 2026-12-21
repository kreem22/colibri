/* PRE-C31-05 — focused, model-free test of the opt-in phase worker budgets.
 *
 * No model, no engine launch, no service. Compiles phase_workers.h directly
 * and checks: disabled mode is a strict no-op; valid budgets map to the
 * intended phases (including the explicit verification policy); invalid or
 * unsupported configurations are refused and leave behavior unchanged; the
 * startup ICV is restored (reversible); actual OpenMP team size follows the
 * ICV inside a real parallel region.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <omp.h>
#include "../phase_workers.h"

static int failures;

#define CHECK(cond, msg) do {                                            \
    if (!(cond)) { printf("FAIL %s (line %d)\n", (msg), __LINE__); failures++; } \
} while (0)

static int team_size(void)
{
    int n = 0;
#pragma omp parallel
    {
#pragma omp single
        n = omp_get_num_threads();
    }
    return n;
}

static void clear_env(void)
{
    unsetenv("COLI_PHASE_WORKERS");
    unsetenv("COLI_PHASE_VERIFY");
}

int main(void)
{
    omp_set_num_threads(6);              /* deterministic startup ICV for the test */
    int base = omp_get_max_threads();
    CHECK(base == 6, "startup ICV is 6");
    CHECK(team_size() == 6, "startup team is 6");

    /* 1. Disabled mode: no environment, strict no-op. */
    clear_env();
    phase_workers_init();
    CHECK(!g_pw_on, "unset env disables the feature");
    phase_workers_set(PW_PREFILL);
    phase_workers_set(PW_DECODE);
    phase_workers_set_verify();
    CHECK(omp_get_max_threads() == base, "disabled: prefill/decode/verify are no-ops");
    phase_workers_restore();
    CHECK(omp_get_max_threads() == base, "disabled: restore is a no-op");
    CHECK(team_size() == 6, "disabled: real team unchanged");

    /* 2. Supported candidate 6/4, default verification treatment. */
    clear_env();
    setenv("COLI_PHASE_WORKERS", "6/4", 1);
    phase_workers_init();
    CHECK(g_pw_on && g_pw_prefill == 6 && g_pw_decode == 4 && !g_pw_verify_prefill,
          "6/4 accepted with verify=decode");
    phase_workers_set(PW_PREFILL);
    CHECK(omp_get_max_threads() == 6 && team_size() == 6, "prefill uses 6 (ICV and team)");
    phase_workers_set(PW_DECODE);
    CHECK(omp_get_max_threads() == 4 && team_size() == 4, "decode uses 4 (ICV and team)");
    phase_workers_set_verify();
    CHECK(omp_get_max_threads() == 4 && team_size() == 4, "verify defaults to decode budget (4)");
    phase_workers_restore();
    CHECK(omp_get_max_threads() == base && team_size() == 6, "restore returns to startup ICV/team");

    /* 3. Explicit verification policy = prefill. */
    clear_env();
    setenv("COLI_PHASE_WORKERS", "6/4", 1);
    setenv("COLI_PHASE_VERIFY", "prefill", 1);
    phase_workers_init();
    CHECK(g_pw_on && g_pw_verify_prefill, "verify=prefill accepted");
    phase_workers_set(PW_DECODE);
    phase_workers_set_verify();
    CHECK(omp_get_max_threads() == 6 && team_size() == 6, "verify=prefill uses 6");
    phase_workers_restore();
    CHECK(omp_get_max_threads() == base, "restore after policy case");

    /* 4. Repeated cycles: no drift across requests. */
    clear_env();
    setenv("COLI_PHASE_WORKERS", "6/4", 1);
    phase_workers_init();
    for (int i = 0; i < 5; i++) {
        phase_workers_set(PW_PREFILL);
        CHECK(omp_get_max_threads() == 6, "cycle prefill 6");
        phase_workers_set(PW_DECODE);
        phase_workers_set_verify();
        CHECK(omp_get_max_threads() == 4, "cycle decode+verify 4");
        phase_workers_restore();
        CHECK(omp_get_max_threads() == base, "cycle restore 6");
    }

    /* 5. Invalid / unsupported configurations: refused, behavior unchanged. */
    const char *bad[] = {"6", "6/4/2", "/4", "6/", "0/4", "6/0", "7/4",
                         "4/7", "x/4", "6/x", "-1/4", "6/99999999999999999999"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        clear_env();
        setenv("COLI_PHASE_WORKERS", bad[i], 1);
        omp_set_num_threads(base);
        phase_workers_init();
        CHECK(!g_pw_on, "invalid config refused");
        phase_workers_set(PW_PREFILL);
        phase_workers_set(PW_DECODE);
        phase_workers_set_verify();
        CHECK(omp_get_max_threads() == base, "invalid config leaves ICV unchanged");
        phase_workers_restore();
    }
    clear_env();
    setenv("COLI_PHASE_WORKERS", "6/4", 1);
    setenv("COLI_PHASE_VERIFY", "sometimes", 1);
    omp_set_num_threads(base);
    phase_workers_init();
    CHECK(!g_pw_on, "invalid verification policy refuses whole configuration");
    phase_workers_set(PW_DECODE);
    CHECK(omp_get_max_threads() == base, "invalid policy leaves ICV unchanged");

    /* 6. Degenerate but supported 6/6. */
    clear_env();
    setenv("COLI_PHASE_WORKERS", "6/6", 1);
    phase_workers_init();
    CHECK(g_pw_on, "6/6 accepted");
    phase_workers_set(PW_PREFILL);
    phase_workers_set(PW_DECODE);
    CHECK(omp_get_max_threads() == 6, "6/6 keeps 6 in both phases");
    phase_workers_restore();

    clear_env();
    if (failures) { printf("test_phase_workers: %d FAILURE(S)\n", failures); return 1; }
    printf("test_phase_workers: PASS (disabled, 6/4, verify policies, cycles, %zu invalid, 6/6)\n",
           sizeof bad / sizeof bad[0]);
    return 0;
}
