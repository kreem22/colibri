#ifndef COLI_PHASE_WORKERS_H
#define COLI_PHASE_WORKERS_H
/* phase_workers.h — opt-in, per-phase OpenMP worker budgets (PRE-C31-05).
 *
 * This is a bounded experimental prototype, NOT a scheduler or a workforce
 * framework. It never creates, destroys, binds or owns a thread: libgomp owns
 * the pool. The only thing it changes is the nthreads-var ICV of the calling
 * (engine) thread through the standard runtime API omp_set_num_threads(),
 * which takes effect immediately (see omp_tune.h's note on why thread count
 * needs no re-exec, unlike OMP_WAIT_POLICY).
 *
 * Opt in with:
 *   COLI_PHASE_WORKERS=<prefill>/<decode>   e.g. 6/4
 *   COLI_PHASE_VERIFY=decode|prefill        default: decode
 *
 * With the variable unset (or invalid) every function here is a no-op, so the
 * existing engine behavior and canonical production defaults are preserved.
 * Both budgets must be >= 1 and <= the startup ICV (omp_get_max_threads()
 * after coli_omp_tune_threads()). The ceiling is mandatory: qwen36.c sizes
 * its per-thread attention scratch (m->attn_sc_thr) from the startup ICV, so
 * a larger phase budget would index beyond that allocation. Unsupported
 * configurations are refused explicitly with a diagnostic, never guessed.
 *
 * Speculative verification is NEVER silently classified as ordinary decode:
 * it has its own named setting. The default "decode" matches the condition
 * under which PRE-C31-04 measured the pattern-decode gain (lookup was on and
 * its verifies were included in the decode metric). "prefill" is available
 * for a sensitivity arm without changing any other phase.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _OPENMP
#include <omp.h>
#endif

typedef enum { PW_PREFILL = 0, PW_DECODE = 1 } pw_phase;

static int  g_pw_on;
static int  g_pw_base;      /* startup ICV, restored between requests */
static int  g_pw_prefill;
static int  g_pw_decode;
static int  g_pw_verify_prefill;   /* 0 = decode (default), 1 = prefill */

static void phase_workers_init(void)
{
    g_pw_on = 0;
    const char *v = getenv("COLI_PHASE_WORKERS");
    if (!v || !*v) return;                       /* disabled: no-op mode */

    int cap = 1;
#ifdef _OPENMP
    cap = omp_get_max_threads();                 /* after coli_omp_tune_threads */
#endif
    if (cap < 1) cap = 1;

    char buf[64];
    size_t n = strlen(v);
    if (n == 0 || n >= sizeof buf) {
        fprintf(stderr, "[phase-workers] disabled: COLI_PHASE_WORKERS malformed\n");
        return;
    }
    memcpy(buf, v, n + 1);
    char *slash = strchr(buf, '/');
    if (!slash || slash == buf || !slash[1] || strchr(slash + 1, '/')) {
        fprintf(stderr, "[phase-workers] disabled: expected COLI_PHASE_WORKERS=<prefill>/<decode>\n");
        return;
    }
    *slash = '\0';
    char *end_a = NULL, *end_b = NULL;
    long a = strtol(buf, &end_a, 10), b = strtol(slash + 1, &end_b, 10);
    if (*end_a || *end_b || a < 1 || b < 1 || a > cap || b > cap) {
        fprintf(stderr, "[phase-workers] disabled: budgets must be 1..%d (startup OpenMP team)\n", cap);
        return;
    }

    const char *vp = getenv("COLI_PHASE_VERIFY");
    if (vp && *vp) {
        if (!strcmp(vp, "decode"))       g_pw_verify_prefill = 0;
        else if (!strcmp(vp, "prefill")) g_pw_verify_prefill = 1;
        else {
            fprintf(stderr, "[phase-workers] disabled: COLI_PHASE_VERIFY must be decode|prefill\n");
            return;
        }
    } else g_pw_verify_prefill = 0;

    g_pw_base = cap;
    g_pw_prefill = (int)a;
    g_pw_decode = (int)b;
    g_pw_on = 1;
    fprintf(stderr,
            "[phase-workers] enabled: prefill=%d decode=%d verify=%s base=%d\n",
            g_pw_prefill, g_pw_decode,
            g_pw_verify_prefill ? "prefill" : "decode", g_pw_base);
}

static void phase_workers_set(pw_phase phase)
{
#ifdef _OPENMP
    if (!g_pw_on) return;                        /* disabled: exact old behavior */
    int want = phase == PW_PREFILL ? g_pw_prefill : g_pw_decode;
    if (want != omp_get_max_threads()) omp_set_num_threads(want);
#else
    (void)phase;
#endif
}

static void phase_workers_set_verify(void)
{
    phase_workers_set(g_pw_verify_prefill ? PW_PREFILL : PW_DECODE);
}

static void phase_workers_restore(void)
{
#ifdef _OPENMP
    if (g_pw_on && omp_get_max_threads() != g_pw_base)
        omp_set_num_threads(g_pw_base);
#endif
}

#endif /* COLI_PHASE_WORKERS_H */
