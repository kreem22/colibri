/* Model-free controls for the production lifecycle functions in qwen36.c.
 * Each scenario runs in its own process; intentionally retained ownership is
 * never force-freed or retried by the test after the production boundary. */
#define main qwen36_main_unused
#include "../qwen36.c"
#undef main

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(const char *case_name, const char *why) {
    fprintf(stderr, "FAIL %s: %s\n", case_name, why);
    return 1;
}

static void profile_defaults(void) {
    setenv("SERVE", "1", 1);
    unsetenv("CLEF_RECORDS");
    unsetenv("CLEF_TOKENIZE");
    g_q36_mux_slots = 1;
    g_clef = 0;
    g_pending_image.present = 0;
    c30e_cctv_capture_test_reset();
}

int main(int argc, char **argv) {
    if (argc != 2) return fail("args", "expected one case");
    const char *which = argv[1];
    profile_defaults();
    if (!strcmp(which, "off")) {
        unsetenv("C30E_CCTV");
        uint64_t allocs = c30e_cctv_capture_test_adapter_allocation_count();
        if (q36_cctv_test_select() || !q36_cctv_test_opportunity_available())
            return fail(which, "runtime-OFF selected an attempt");
        q36_cctv_test_accept();
        if (c30e_cctv_get_tier() != C30E_CCTV_TIER_OFF ||
            allocs != c30e_cctv_capture_test_adapter_allocation_count() ||
            q36_cctv_test_retained_context())
            return fail(which, "runtime-OFF performed capture side effects");
        return 0;
    }
    if (setenv("C30E_CCTV", "1", 1)) return fail(which, "setenv");

    if (!strcmp(which, "excluded")) {
        unsetenv("SERVE");
        if (q36_cctv_test_select() || !q36_cctv_test_opportunity_available())
            return fail(which, "CLI path consumed opportunity");
        setenv("SERVE", "1", 1);
        setenv("CLEF_RECORDS", "1", 1);
        if (q36_cctv_test_select() || !q36_cctv_test_opportunity_available())
            return fail(which, "Clef diagnostic path consumed opportunity");
        unsetenv("CLEF_RECORDS");
        g_q36_mux_slots = 2;
        if (q36_cctv_test_select() || !q36_cctv_test_opportunity_available())
            return fail(which, "mux consumed opportunity");
        g_q36_mux_slots = 1;
        g_clef = 1;
        if (q36_cctv_test_select() || !q36_cctv_test_opportunity_available())
            return fail(which, "Clef consumed opportunity");
        g_clef = 0;
        g_pending_image.present = 1;
        if (q36_cctv_test_select() || !q36_cctv_test_opportunity_available())
            return fail(which, "vision consumed opportunity");
        return 0;
    }

    if (!q36_cctv_test_select() || q36_cctv_test_opportunity_available())
        return fail(which, "eligible SUBMIT did not consume one-shot");
    if (!strcmp(which, "rejected")) {
        q36_cctv_test_finish(Q36_CCTV_NOT_ADMITTED);
        if (q36_cctv_test_admitted() || q36_cctv_test_selected() ||
            q36_cctv_test_outcome() != Q36_CCTV_NOT_ADMITTED ||
            c30e_cctv_get_tier() != C30E_CCTV_TIER_OFF)
            return fail(which, "pre-ACCEPT rejection initialized recorder");
        if (q36_cctv_test_select())
            return fail(which, "second request restarted observation");
        return 0;
    }

    if (!strcmp(which, "alloc-fail") ||
        !strcmp(which, "alloc-fail-normal") ||
        !strcmp(which, "alloc-fail-stop") ||
        !strcmp(which, "alloc-fail-cancel"))
        c30e_cctv_capture_test_fail_allocation(1);
    if (!strcmp(which, "init-fail") ||
        !strcmp(which, "init-fail-normal") ||
        !strcmp(which, "init-fail-stop") ||
        !strcmp(which, "init-fail-cancel"))
        c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_INIT);
    if (!strcmp(which, "transient"))
        c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE);
    q36_cctv_test_accept();
    if (!q36_cctv_test_admitted() || !q36_cctv_test_selected())
        return fail(which, "ACCEPT boundary state incorrect");

    if (!strcmp(which, "alloc-fail") ||
        !strcmp(which, "alloc-fail-normal") ||
        !strcmp(which, "alloc-fail-stop") ||
        !strcmp(which, "alloc-fail-cancel")) {
        if (q36_cctv_test_retained_context() ||
            c30e_cctv_get_tier() != C30E_CCTV_TIER_OFF)
            return fail(which, "allocation failure acquired recorder");
        if (!strcmp(which, "alloc-fail-normal") ||
            !strcmp(which, "alloc-fail-stop") ||
            !strcmp(which, "alloc-fail-cancel")) {
            if (!strcmp(which, "alloc-fail-stop"))
                q36_cctv_test_mark_control(0);
            if (!strcmp(which, "alloc-fail-cancel"))
                q36_cctv_test_mark_control(1);
            int before = q36_cctv_test_outcome();
            if (before != Q36_CCTV_START_FAILED)
                return fail(which, "allocation failure outcome before finalizer changed");
            q36_cctv_test_finish_preserve();
            if (q36_cctv_test_outcome() != before ||
                q36_cctv_test_outcome() != Q36_CCTV_START_FAILED)
                return fail(which, "allocation failure outcome changed");
            if (q36_cctv_test_select())
                return fail(which, "allocation failure allowed later restart");
        }
        return 0;
    }
    if (!strcmp(which, "init-fail") ||
        !strcmp(which, "init-fail-normal") ||
        !strcmp(which, "init-fail-stop") ||
        !strcmp(which, "init-fail-cancel")) {
        if (q36_cctv_test_begin_status() != C30E_CCTV_CAPTURE_ALLOC_FAILED ||
            q36_cctv_test_retained_context() ||
            c30e_cctv_get_tier() != C30E_CCTV_TIER_OFF)
            return fail(which, "init failure did not release safely");
        if (!strcmp(which, "init-fail-normal") ||
            !strcmp(which, "init-fail-stop") ||
            !strcmp(which, "init-fail-cancel")) {
            if (!strcmp(which, "init-fail-stop"))
                q36_cctv_test_mark_control(0);
            if (!strcmp(which, "init-fail-cancel"))
                q36_cctv_test_mark_control(1);
            int before = q36_cctv_test_outcome();
            if (before != Q36_CCTV_START_FAILED)
                return fail(which, "init failure outcome before finalizer changed");
            q36_cctv_test_finish_preserve();
            if (q36_cctv_test_outcome() != before ||
                q36_cctv_test_outcome() != Q36_CCTV_START_FAILED)
                return fail(which, "init failure outcome changed");
            if (q36_cctv_test_select())
                return fail(which, "init failure allowed later restart");
        }
        return 0;
    }
    if (!strcmp(which, "transient")) {
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        if (q36_cctv_test_finalize_status() !=
                C30E_CCTV_CAPTURE_FINALIZE_FAILED ||
            q36_cctv_test_retained_context() ||
            q36_cctv_test_destroy_status() !=
                C30E_CCTV_CAPTURE_FINALIZE_FAILED ||
            c30e_cctv_get_tier() != C30E_CCTV_TIER_OFF ||
            q36_cctv_test_evidence())
            return fail(which, "transient cleanup did not release with history");
        return 0;
    }
    if (q36_cctv_test_begin_status() != C30E_CCTV_CAPTURE_OK)
        return fail(which, "begin failed");

    if (!strcmp(which, "degraded")) {
        c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_COMMIT);
        (void)q36_cctv_test_emit(C30E_TASK_END);
    }
    int preserved_outcome = -1;
    if (!strcmp(which, "cancel")) {
        q36_cctv_test_mark_control(1);
        preserved_outcome = Q36_CCTV_CANCELLED;
    } else if (!strcmp(which, "stop")) {
        q36_cctv_test_mark_control(0);
        preserved_outcome = Q36_CCTV_STOPPED;
    } else if (!strcmp(which, "prefill-cancel")) {
        q36_cctv_test_mark_control(1);
        q36_cctv_test_finish_preserve();
    } else if (!strcmp(which, "prefill-stop")) {
        q36_cctv_test_mark_control(0);
        q36_cctv_test_finish_preserve();
    } else if (!strcmp(which, "decode-cancel")) {
        q36_cctv_test_mark_control(1);
        q36_cctv_test_finish_preserve();
    } else if (!strcmp(which, "decode-stop")) {
        q36_cctv_test_mark_control(0);
        q36_cctv_test_finish_preserve();
    } else if (!strcmp(which, "ordinary-terminal")) {
        q36_cctv_test_finish_preserve();
    } else if (!strcmp(which, "alloc-fail-normal")) {
        q36_cctv_test_finish_preserve();
    } else if (!strcmp(which, "alloc-fail-stop")) {
        q36_cctv_test_mark_control(0);
        q36_cctv_test_finish_preserve();
    } else if (!strcmp(which, "alloc-fail-cancel")) {
        q36_cctv_test_mark_control(1);
        q36_cctv_test_finish_preserve();
    } else if (!strcmp(which, "init-fail-normal")) {
        q36_cctv_test_finish_preserve();
    } else if (!strcmp(which, "init-fail-stop")) {
        q36_cctv_test_mark_control(0);
        q36_cctv_test_finish_preserve();
    } else if (!strcmp(which, "init-fail-cancel")) {
        q36_cctv_test_mark_control(1);
        q36_cctv_test_finish_preserve();
    } else if (!strcmp(which, "persistent")) {
        c30e_cctv_capture_test_fail_operations(C30E_CCTV_CAPTURE_TEST_FAIL_RETIRE);
        q36_cctv_test_persistent_cleanup(1);
        q36_cctv_test_finish(Q36_CCTV_NORMAL);
        c30e_cctv_capture *owned = q36_cctv_test_retained_context();
        if (!owned ||
            q36_cctv_test_finalize_status() !=
                C30E_CCTV_CAPTURE_FINALIZE_FAILED ||
            q36_cctv_test_destroy_status() !=
                C30E_CCTV_CAPTURE_FINALIZE_FAILED ||
            c30e_cctv_get_tier() == C30E_CCTV_TIER_OFF)
            return fail(which, "persistent cleanup did not retain ownership");
        if (q36_cctv_test_select() || q36_cctv_test_retained_context() != owned)
            return fail(which, "retained context was lost or reused");
        return 0;
    } else {
        preserved_outcome = Q36_CCTV_NORMAL;
    }

    if (preserved_outcome != -1) {
        int before = q36_cctv_test_outcome();
        if (before != preserved_outcome)
            return fail(which, "outcome before no-override finalizer changed");
        q36_cctv_test_finish_preserve();
        if (q36_cctv_test_outcome() != before ||
            q36_cctv_test_outcome() != preserved_outcome)
            return fail(which, "outcome changed across no-override finalizer");
    }

    if (q36_cctv_test_retained_context() ||
        q36_cctv_test_destroy_status() == C30E_CCTV_CAPTURE_WRONG_THREAD)
        return fail(which, "released context handle not cleared");
    const c30e_cctv_evidence *ev = q36_cctv_test_evidence();
    if (!ev || !ev->final_snapshot_available)
        return fail(which, "final evidence unavailable");
    if (!strcmp(which, "normal") || !strcmp(which, "stop") ||
        !strcmp(which, "prefill-stop") || !strcmp(which, "decode-stop") ||
        !strcmp(which, "ordinary-terminal")) {
        if (ev->event_count != 3 ||
            ev->emission_attempts != 3 ||
            ev->emission_refusals != 0 ||
            ev->final_stats.attempted != 3 ||
            ev->final_stats.accepted != 3 ||
            ev->final_stats.committed != 3 ||
            ev->final_stats.collected != 3 ||
            ev->final_stats.lost != 0 ||
            ev->final_stats.pending != 0 ||
            ev->final_stats.outstanding != 0 ||
            ev->final_stats.dropped_capacity != 0 ||
            ev->final_stats.dropped_retired != 0 ||
            ev->final_stats.dropped_shutdown != 0 ||
            ev->final_stats.dropped_conflict != 0 ||
            ev->final_stats.dropped_invalid != 0 ||
            ev->quality_status != C30E_CCTV_CAPTURE_OK ||
            ev->emission_loss || ev->collection_failure ||
            ev->sink_overflow || ev->discarded_events ||
            ev->manifest.schema_version != C30E_CCTV_SCHEMA_VERSION)
            return fail(which, "successful recorder final accounting or zero-loss identity mismatch");
        if (memcmp(ev->snapshot_run_id, ev->manifest.run_id,
                   C30E_CCTV_RUN_ID_BYTES) != 0)
            return fail(which, "snapshot run ID is not bound to manifest");
        const c30e_cctv_capture_identity *identity =
            q36_cctv_test_identity();
        if (!identity ||
            ev->request_sequence != identity->request_sequence ||
            ev->forward_id != identity->forward_id ||
            ev->task_id != identity->task_id)
            return fail(which, "evidence identity is inconsistent");
        if (ev->events[0].hdr.event_family != C30E_EV_TASK ||
            ev->events[0].task.task_state != C30E_TASK_CREATED ||
            ev->events[1].hdr.event_family != C30E_EV_TASK ||
            ev->events[1].task.task_state != C30E_TASK_BEGIN ||
            ev->events[2].hdr.event_family != C30E_EV_TASK ||
            ev->events[2].task.task_state != C30E_TASK_END)
            return fail(which, "successful capture task event sequence mismatch");
        for (unsigned i = 0; i < 3; i++) {
            if (memcmp(ev->events[i].hdr.request_id, identity->request_id,
                       C30E_CCTV_REQUEST_ID_BYTES) != 0 ||
                ev->events[i].hdr.forward_id != ev->forward_id ||
                ev->events[i].hdr.task_id != ev->task_id ||
                ev->events[i].hdr.producer_sequence != i)
                return fail(which, "event identity or recorder sequence mismatch");
        }
    }
    if (!strcmp(which, "degraded") &&
        ev->quality_status != C30E_CCTV_CAPTURE_EMISSION_LOSS)
        return fail(which, "degraded quality was not preserved");
    if ((!strcmp(which, "cancel") || !strcmp(which, "prefill-cancel") ||
         !strcmp(which, "decode-cancel")) && !ev->abandoned)
        return fail(which, "cancellation was mislabeled as completion");
    if ((!strcmp(which, "stop") || !strcmp(which, "normal") ||
         !strcmp(which, "prefill-stop") || !strcmp(which, "decode-stop") ||
         !strcmp(which, "ordinary-terminal")) && ev->abandoned)
        return fail(which, "non-cancel outcome marked abandoned");
    if (q36_cctv_test_select())
        return fail(which, "subsequent request restarted observation");
    if (!strcmp(which, "release")) {
        q36_cctv_release_evidence();
        if (q36_cctv_test_evidence())
            return fail(which, "evidence owner did not release at boundary");
    }
    return 0;
}
