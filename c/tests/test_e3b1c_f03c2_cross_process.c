/*
 * E3B1C-F03C2-R3 — Cross-process cooperative fixture (synthetic, test-side only).
 *
 * Separate, explicitly cooperating local test components: a producer process
 * and a receiver process, communicating via a supervisor-provisioned bounded
 * temp file (ordinary local facility). The existing in-process exporter and
 * receiver-acceptance contract are reused unchanged. No debugger sessions,
 * no signals, no forced termination, no hanging processes, no production
 * engine interaction.
 *
 * Build:
 *   clang -std=c11 -O1 -DC30E_CCTV_ENABLED=1 -Ic \
 *       c/tests/test_e3b1c_f03c2_cross_process.c \
 *       c/tests/c30e_cctv_cooperative_transfer.c \
 *       c/tests/c30e_cctv_cooperative_export.c \
 *       c/c30e_cctv_observer.c c/c30e_cctv_capture.c c/c30e_cctv_validator.c \
 *       -lpthread -o <path>/test_e3b1c_f03c2_cross_process
 *
 * Usage:
 *   fixture producer <tmpdir> <attempt_id> <capacity>
 *   fixture receiver <tmpdir> <attempt_id> <completion_observed> <owned_copy_bytes>
 *   fixture supervisor <exe_path>
 *
 * Receiver exit codes (discriminating controls):
 *   0  accepted
 *   10 refused: lengths_exceed_bounds
 *   11 refused: attempt_mismatch
 *   12 refused: completion_not_observed
 *   13 refused: other validation refusal
 *   14 refused: aggregate_exceeded
 *   15 refused: record_content_mismatch (logical-record content inequality)
 *   1  infrastructure failure (file missing, read error, allocation failure,
 *      provisioning bound violation)
 *
 * R3 corrections (A-D), no architecture change:
 *   A  Completion observation: the supervisor derives `completion_observed`
 *      only after it has obtained and validated the producer completion
 *      outcome (producer exit status plus artifact header verification). The
 *      producer no longer asserts supervisor completion observation. A
 *      discriminating control shows completion is NOT reported when that
 *      validation does not succeed.
 *   A' (R3A) Completion-observation operation must succeed before its resulting
 *      status is interpreted. `validate_completion_outcome` returns a tri-state:
 *      1 = observation succeeded AND outcome successful; 0 = observation
 *      succeeded AND outcome unsuccessful (observed unsuccessful producer
 *      outcome); -1 = observation FAILED (artifact unavailable / short header /
 *      read error). An observation failure is NOT evidence of successful normal
 *      completion and is distinguished from an observed unsuccessful producer
 *      outcome. New discriminating control `observation_failure_distinction`.
 *   B  Resource accounting: normal controls pass the ACTUAL receiver-owned
 *      allocation (the provisioned artifact size) as `owned_copy_bytes`; the
 *      aggregate ceiling control remains a SYNTHETIC accounting-only negative
 *      control (64 MiB + 1). The single 64 MiB ceiling is preserved.
 *   C  Logical-record preservation: the receiver compares decoded event
 *      records against a KNOWN SYNTHETIC REFERENCE (event family + task-state
 *      sequence), not merely declared-length equality. A discriminating
 *      control alters one record and re-signs the checksum so only content
 *      comparison can detect it.
 *   D  Terminology: the attempt-binding control is named honestly; attempt
 *      binding is distinguished from authenticated producer provenance, which
 *      is NOT introduced and remains NOT QUALIFIED.
 */
#include "c30e_cctv_cooperative_transfer.h"
#include "c30e_cctv_validator.h"
#include "c30e_cctv_observer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>

static int g_failures = 0;
static int g_total = 0;

static int run_control(const char *name, int (*fn)(void)) {
    g_total++;
    int rc = fn();
    printf("CONTROL %s %s\n", name, rc == 0 ? "PASS" : "FAIL");
    fflush(stdout);
    if (rc != 0) g_failures++;
    return rc;
}

/* ---- R3-C: known synthetic reference logical records ----
 * genuine_finalize() emits exactly these task-state records, in this order.
 * Content is preserved iff the receiving boundary decodes the same family and
 * the same task-state sequence. This is a CONTENT check, not a length check. */
static const uint8_t kReferenceTaskStates[] = {
    (uint8_t)C30E_TASK_CREATED,
    (uint8_t)C30E_TASK_BEGIN,
    (uint8_t)C30E_TASK_END
};
#define REFERENCE_RECORD_COUNT \
    (sizeof(kReferenceTaskStates) / sizeof(kReferenceTaskStates[0]))

static c30e_cctv_evidence *genuine_finalize(c30e_cctv_capture **ctx_out) {
    c30e_cctv_capture_config cfg;
    c30e_cctv_capture_config_set_defaults(&cfg);
    cfg.runtime_tier = C30E_CCTV_TIER_BASELINE;
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_capture_context_init(&ctx, &cfg);
    if (!ctx) return NULL;
    c30e_cctv_capture_status st = c30e_cctv_capture_begin(ctx);
    if (st == C30E_CCTV_CAPTURE_OK)
        st = c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_CREATED);
    if (st == C30E_CCTV_CAPTURE_OK)
        st = c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_BEGIN);
    if (st == C30E_CCTV_CAPTURE_OK)
        st = c30e_cctv_capture_emit_task_state(ctx, C30E_TASK_END);
    c30e_cctv_evidence *ev = NULL;
    if (st == C30E_CCTV_CAPTURE_OK) st = c30e_cctv_capture_finalize(ctx, &ev);
    *ctx_out = ctx;
    if (st != C30E_CCTV_CAPTURE_OK || !ev) return NULL;
    return ev;
}

static void release_all(c30e_cctv_capture *ctx, c30e_cctv_evidence *ev) {
    if (ctx) (void)c30e_cctv_capture_context_destroy(&ctx);
    c30e_cctv_capture_evidence_release(ev);
}

/* ---- producer role ---- */
static int role_producer(const char *tmpdir, uint64_t attempt_id, size_t capacity) {
    c30e_cctv_capture *ctx = NULL;
    c30e_cctv_evidence *ev = genuine_finalize(&ctx);
    if (!ev) { release_all(ctx, NULL); return 1; }
    uint8_t *storage = calloc(1, capacity ? capacity : 1);
    if (!storage) { release_all(ctx, ev); return 1; }
    c30e_coop_transfer_channel ch;
    memset(&ch, 0, sizeof ch);
    ch.storage = storage;
    ch.capacity = capacity;
    ch.descriptor_id = 0xDEF00DULL;
    ch.attempt_id = attempt_id;
    ch.state = C30E_COOP_TRANSFER_STATE_FRESH;
    /* R3-A: the producer does NOT assert supervisor completion observation.
     * Completion evidence is supervisor-owned and is validated by the
     * supervisor after it obtains the producer outcome. */
    ch.supervisor_completion_observed = 0;
    c30e_coop_transfer_status st = c30e_coop_transfer_produce(&ch, ev);
    if (st != C30E_COOP_TRANSFER_OK) {
        printf("producer refused: %s\n", c30e_coop_transfer_status_name(st));
        free(storage); release_all(ctx, ev); return 2;
    }
    /* Logical-record preservation at the producer: verify exported event
     * records match the source (in-memory, pre-transfer). */
    const c30e_coop_transfer_header *hdr = (const c30e_coop_transfer_header *)storage;
    uint64_t blob_total = hdr->declared_blob_size;
    const uint8_t *blob = storage + sizeof(c30e_coop_transfer_header);
    c30e_coop_layout layout;
    if (!c30e_coop_export_layout(ev, &layout)) {
        free(storage); release_all(ctx, ev); return 1;
    }
    if (layout.event_count != (uint64_t)ev->event_count) {
        free(storage); release_all(ctx, ev); return 1;
    }
    const uint8_t *src_events = (const uint8_t *)ev->events;
    const uint8_t *blob_events = blob + layout.events_offset;
    if (layout.event_count > 0 &&
        memcmp(src_events, blob_events, (size_t)layout.event_count * sizeof(c30e_cctv_event)) != 0) {
        printf("producer: event record mismatch\n");
        free(storage); release_all(ctx, ev); return 1;
    }
    char path[4096];
    snprintf(path, sizeof path, "%s/evidence.bin", tmpdir);
    int fd = open(path, O_CREAT | O_WRONLY | O_TRUNC, 0600);
    if (fd < 0) { free(storage); release_all(ctx, ev); return 1; }
    size_t total = sizeof(c30e_coop_transfer_header) + (size_t)blob_total;
    if (write(fd, storage, total) != (ssize_t)total) {
        close(fd); free(storage); release_all(ctx, ev); return 1;
    }
    close(fd);
    free(storage); release_all(ctx, ev);
    return 0;
}

/* ---- R3-C: receiver-side logical-record CONTENT verification ----
 * Decode the pointer-free event records directly from the blob and compare
 * their family + task-state sequence against the known synthetic reference.
 * Length equality (checked by the accept path) is necessary but NOT
 * sufficient; this is the content-equality discriminator. */
static int verify_reference_records(const uint8_t *storage, size_t file_size,
                                    uint64_t observed_event_count) {
    if (observed_event_count != (uint64_t)REFERENCE_RECORD_COUNT) return 1;
    const c30e_coop_transfer_header *hdr =
        (const c30e_coop_transfer_header *)storage;
    /* Declared length must match the actual received file (precondition). */
    if (sizeof(c30e_coop_transfer_header) + hdr->declared_blob_size !=
        (uint64_t)file_size) return 1;
    const uint8_t *blob = storage + sizeof(c30e_coop_transfer_header);
    size_t events_off = C30E_COOP_BLOB_MANIFEST_OFFSET
        + sizeof(c30e_cctv_run_manifest)
        + sizeof(c30e_cctv_stats)
        + sizeof(c30e_cctv_capture_scope);
    if (events_off > hdr->declared_blob_size) return 1;
    if ((uint64_t)events_off +
        observed_event_count * C30E_COOP_EVENT_RECORD_BYTES >
        hdr->declared_blob_size) return 1;
    const uint8_t *rec = blob + events_off;
    for (size_t i = 0; i < REFERENCE_RECORD_COUNT; i++) {
        c30e_cctv_event_header eh;
        memcpy(&eh, rec + i * C30E_COOP_EVENT_RECORD_BYTES, sizeof eh);
        uint8_t state = 0;
        memcpy(&state,
               rec + i * C30E_COOP_EVENT_RECORD_BYTES + sizeof(c30e_cctv_event_header),
               1);
        if (eh.event_family != (uint32_t)C30E_EV_TASK ||
            state != kReferenceTaskStates[i]) return 1;
    }
    return 0;
}

/* ---- receiver role ---- */
static int role_receiver(const char *tmpdir, uint64_t attempt_id, int completion_observed,
                         uint64_t owned_copy_bytes) {
    char path[4096];
    snprintf(path, sizeof path, "%s/evidence.bin", tmpdir);
    int fd = open(path, O_RDONLY);
    if (fd < 0) { printf("receiver: cannot open file\n"); return 1; }
    struct stat fst;
    if (fstat(fd, &fst) != 0) { close(fd); return 1; }
    size_t size = (size_t)fst.st_size;
    /* Provisioning bounds validated BEFORE resource allocation. */
    if (size > (size_t)C30E_CCTV_CAPTURE_BYTE_BUDGET_MAX) {
        printf("receiver: size %zu exceeds ceiling\n", size);
        close(fd); return 1;
    }
    uint8_t *storage = malloc(size ? size : 1);
    if (!storage) { close(fd); return 1; }
    ssize_t n = read(fd, storage, size);
    close(fd);
    if (n != (ssize_t)size) { free(storage); return 1; }
    c30e_coop_transfer_channel ch;
    memset(&ch, 0, sizeof ch);
    ch.storage = storage;
    ch.capacity = size;
    ch.descriptor_id = 0xDEF00DULL;
    ch.attempt_id = attempt_id;
    ch.state = C30E_COOP_TRANSFER_STATE_PUBLISHED;
    ch.supervisor_completion_observed = (uint32_t)completion_observed;
    c30e_coop_transfer_verdict verdict;
    memset(&verdict, 0, sizeof verdict);
    /* Independently owned storage: receiver-owned copies accounted separately.
     * Normal controls pass the ACTUAL allocation size; the aggregate ceiling
     * control passes a SYNTHETIC accounting-only value. */
    c30e_coop_transfer_status st = c30e_coop_transfer_accept(&ch, &verdict, owned_copy_bytes);
    printf("receiver verdict: accepted=%d integrity=%d attempt_binding=%d abi=%d completeness=%d export_success=%d completion_observed=%d owned_copy_bytes=%llu reject=%s\n",
           verdict.accepted, verdict.transfer_integrity_ok, verdict.attempt_binding_ok,
           verdict.abi_compatible, verdict.capture_completeness_established,
           verdict.export_success, verdict.producer_completion_observed,
           (unsigned long long)owned_copy_bytes,
           c30e_coop_transfer_reject_name((c30e_coop_transfer_reject)verdict.reject_reason));
    /* Receiver-side logical-record CONTENT preservation verification. */
    if (verdict.accepted &&
        verify_reference_records(storage, size, verdict.observed_event_count) != 0) {
        printf("receiver: logical-record content mismatch at receiving boundary\n");
        free(storage); return 15;
    }
    free(storage); /* normal resource release */
    if (st == C30E_COOP_TRANSFER_OK && verdict.accepted) return 0;
    switch (verdict.reject_reason) {
    case C30E_COOP_TRANSFER_REJECT_LENGTHS_EXCEED_BOUNDS: return 10;
    case C30E_COOP_TRANSFER_REJECT_ATTEMPT_MISMATCH: return 11;
    case C30E_COOP_TRANSFER_REJECT_COMPLETION_NOT_OBSERVED: return 12;
    case C30E_COOP_TRANSFER_REJECT_AGGREGATE_EXCEEDED: return 14;
    default: return 13;
    }
}

/* ---- supervisor helpers ---- */
static char g_tmpdir[4096];
static const char *g_exe = NULL;

static int spawn_role(const char *role, const char *arg1, const char *arg2, const char *arg3, const char *arg4) {
    pid_t pid = fork();
    if (pid == 0) {
        execl(g_exe, g_exe, role, arg1, arg2, arg3, arg4, (char *)NULL);
        _exit(127);
    }
    if (pid < 0) {
        /* fork failed — infrastructure failure, not successful completion */
        printf("spawn_role: fork failed\n");
        return 1;
    }
    int status = 0;
    pid_t w = waitpid(pid, &status, 0);
    if (w < 0) {
        /* R3B: waitpid failed — observation failure (infrastructure), not
         * successful completion. The supervisor's observation of the intended
         * cooperating fixture component did not succeed; this must NOT be
         * interpreted as successful normal completion. */
        printf("spawn_role: waitpid failed for pid %d\n", (int)pid);
        return 1;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

static int make_tmpdir(void) {
    snprintf(g_tmpdir, sizeof g_tmpdir, "/tmp/f03c2-XXXXXX");
    char *d = mkdtemp(g_tmpdir);
    return d ? 0 : 1;
}

static void cleanup_tmpdir(void) {
    char path[4096]; snprintf(path, sizeof path, "%s/evidence.bin", g_tmpdir);
    unlink(path); rmdir(g_tmpdir);
}

static int verify_cleanup(void) {
    char path[4096]; snprintf(path, sizeof path, "%s/evidence.bin", g_tmpdir);
    if (access(path, F_OK) == 0) return 1;
    if (access(g_tmpdir, F_OK) == 0) return 1;
    return 0;
}

static int artifact_size(const char *tmpdir, size_t *out) {
    char path[4096]; snprintf(path, sizeof path, "%s/evidence.bin", tmpdir);
    struct stat st;
    if (stat(path, &st) != 0) return 1;
    *out = (size_t)st.st_size;
    return 0;
}

/* R3-B: actual receiver-owned allocation accounting. The receiver mallocs
 * the artifact size; normal controls declare that as owned_copy_bytes. */
static const char *actual_owned_arg(const char *tmpdir, char *buf, size_t buflen) {
    size_t sz = 0;
    if (artifact_size(tmpdir, &sz) != 0) sz = 0;
    snprintf(buf, buflen, "%zu", sz);
    return buf;
}

/* R3-A: the supervisor obtains (producer exit status + artifact) and validates
 * the completion outcome before completion may be reported. `producer_rc` is
 * the supervisor-observed producer outcome; a nonzero value models a failed
 * outcome even when an artifact is present (synthetic outcome substitution).
 *
 * R3A correction: tri-state completion observation result.
 *   1 = observation succeeded AND producer outcome successful (completion observed)
 *   0 = observation succeeded AND producer outcome unsuccessful (observed unsuccessful)
 *  -1 = observation FAILED (artifact unavailable / short header / read error).
 *       An observation failure is NOT evidence of successful normal completion
 *       and is distinguished from an observed unsuccessful producer outcome.
 * The completion-observation operation (reading the artifact) must succeed
 * before its resulting status is interpreted. */
static int validate_completion_outcome(const char *tmpdir, uint64_t expected_attempt,
                                      int producer_rc) {
    if (producer_rc != 0) {
        printf("completion_outcome_validated=0 cause=producer_exit\n");
        return 0; /* observed unsuccessful producer outcome */
    }
    char path[4096]; snprintf(path, sizeof path, "%s/evidence.bin", tmpdir);
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        printf("completion_outcome_validated=-1 cause=no_artifact\n");
        return -1; /* observation failure */
    }
    c30e_coop_transfer_header hdr;
    ssize_t n = read(fd, &hdr, sizeof hdr);
    close(fd);
    if (n != (ssize_t)sizeof hdr) {
        printf("completion_outcome_validated=-1 cause=short_header\n");
        return -1; /* observation failure */
    }
    size_t sz = 0;
    int ok = artifact_size(tmpdir, &sz) == 0 &&
        memcmp(hdr.magic, C30E_COOP_TRANSFER_MAGIC, C30E_COOP_TRANSFER_MAGIC_LEN) == 0 &&
        hdr.format_version == C30E_COOP_TRANSFER_FORMAT_VERSION &&
        hdr.role == C30E_COOP_TRANSFER_ROLE &&
        hdr.attempt_id == expected_attempt &&
        hdr.producer_status == (uint32_t)C30E_COOP_EXPORT_OK &&
        hdr.publication_marker == 1 &&
        hdr.declared_total_size == (uint64_t)sizeof(hdr) + hdr.declared_blob_size &&
        hdr.declared_total_size == (uint64_t)sz;
    printf("completion_outcome_validated=%d cause=%s\n", ok ? 1 : 0,
           ok ? "artifact_verified" : "artifact_mismatch");
    return ok ? 1 : 0; /* observed unsuccessful (mismatched artifact) */
}

/* R3-C negative control helper: re-sign the FNV-1a-64 integrity checksum over
 * the same metadata fields and blob as c30e_cctv_cooperative_transfer.c, so a
 * content alteration is not caught by the checksum (only by content compare). */
static uint64_t fixture_checksum(const c30e_coop_transfer_header *hdr,
                                 const uint8_t *blob, size_t blob_len) {
    uint64_t h = 0xcbf29ce484222325ULL;
    uint64_t meta[5];
    meta[0] = hdr->attempt_id;
    meta[1] = hdr->descriptor_id;
    meta[2] = hdr->declared_blob_size;
    meta[3] = hdr->declared_total_size;
    meta[4] = hdr->capture_aggregate_bound;
    for (size_t i = 0; i < 5; i++) {
        const uint8_t *m = (const uint8_t *)&meta[i];
        for (size_t j = 0; j < sizeof(meta[i]); j++) {
            h ^= (uint64_t)m[j]; h *= 0x100000001b3ULL;
        }
    }
    uint32_t ps = hdr->producer_status;
    const uint8_t *ps_p = (const uint8_t *)&ps;
    for (size_t j = 0; j < sizeof(ps); j++) {
        h ^= (uint64_t)ps_p[j]; h *= 0x100000001b3ULL;
    }
    for (size_t i = 0; i < blob_len; i++) {
        h ^= (uint64_t)blob[i]; h *= 0x100000001b3ULL;
    }
    return h;
}

/* Control 1: normal cooperative exchange (actual allocation accounting). */
static int control_normal(void) {
    if (make_tmpdir()) return 1;
    int prc = spawn_role("producer", g_tmpdir, "42", "1048576", NULL);
    if (prc != 0) { cleanup_tmpdir(); return 1; }
    int validated = validate_completion_outcome(g_tmpdir, 42, prc);
    char owned[32]; actual_owned_arg(g_tmpdir, owned, sizeof owned);
    /* R3A: only validated==1 (observation succeeded AND outcome successful)
     * maps to completion_observed=1. Observation failure (-1) and observed
     * unsuccessful (0) both map to completion_observed=0. */
    int rc = spawn_role("receiver", g_tmpdir, "42", validated == 1 ? "1" : "0", owned);
    cleanup_tmpdir();
    if (validated != 1 || rc != 0) return 1;
    return verify_cleanup();
}

/* Control 2: incomplete evidence refusal (truncated file). */
static int control_incomplete(void) {
    if (make_tmpdir()) return 1;
    int rc = spawn_role("producer", g_tmpdir, "42", "1048576", NULL);
    if (rc != 0) { cleanup_tmpdir(); return 1; }
    char path[4096]; snprintf(path, sizeof path, "%s/evidence.bin", g_tmpdir);
    struct stat st;
    if (stat(path, &st) != 0) { cleanup_tmpdir(); return 1; }
    size_t half = (size_t)st.st_size / 2;
    int fd = open(path, O_WRONLY);
    if (fd < 0) { cleanup_tmpdir(); return 1; }
    ftruncate(fd, (off_t)half);
    close(fd);
    rc = spawn_role("receiver", g_tmpdir, "42", "1", "0");
    cleanup_tmpdir();
    if (rc != 10) return 1;
    return verify_cleanup();
}

/* Control 3: attempt-binding refusal (wrong attempt_id). R3-D: honest name.
 * This is ATTEMPT BINDING, not authenticated producer provenance. */
static int control_attempt_binding(void) {
    if (make_tmpdir()) return 1;
    int rc = spawn_role("producer", g_tmpdir, "42", "1048576", NULL);
    if (rc != 0) { cleanup_tmpdir(); return 1; }
    rc = spawn_role("receiver", g_tmpdir, "99", "1", "0"); /* wrong attempt */
    cleanup_tmpdir();
    if (rc != 11) return 1;
    return verify_cleanup();
}

/* Control 4: unavailable completion evidence refusal. */
static int control_completion(void) {
    if (make_tmpdir()) return 1;
    int rc = spawn_role("producer", g_tmpdir, "42", "1048576", NULL);
    if (rc != 0) { cleanup_tmpdir(); return 1; }
    rc = spawn_role("receiver", g_tmpdir, "42", "0", "0"); /* not observed */
    cleanup_tmpdir();
    if (rc != 12) return 1;
    return verify_cleanup();
}

/* Control 5: aggregate resource-ceiling refusal (SYNTHETIC accounting-only
 * negative control: 64 MiB + 1 owned-copy bytes). Actual normal allocations
 * are declared by controls 1/7/8. The 64 MiB ceiling is preserved. */
static int control_aggregate(void) {
    if (make_tmpdir()) return 1;
    int rc = spawn_role("producer", g_tmpdir, "42", "1048576", NULL);
    if (rc != 0) { cleanup_tmpdir(); return 1; }
    rc = spawn_role("receiver", g_tmpdir, "42", "1", "67108865");
    cleanup_tmpdir();
    if (rc != 14) return 1;
    return verify_cleanup();
}

/* Control 6: insufficient capacity refusal (producer with tiny capacity). */
static int control_capacity(void) {
    if (make_tmpdir()) return 1;
    int rc = spawn_role("producer", g_tmpdir, "42", "128", NULL); /* too small */
    cleanup_tmpdir();
    if (rc != 2) return 1;
    return verify_cleanup();
}

/* Control 7: normal resource release — receiver frees storage; verified by
 * successful accept + clean exit + cleanup verification. */
static int control_release(void) {
    if (make_tmpdir()) return 1;
    int prc = spawn_role("producer", g_tmpdir, "42", "1048576", NULL);
    if (prc != 0) { cleanup_tmpdir(); return 1; }
    int validated = validate_completion_outcome(g_tmpdir, 42, prc);
    char owned[32]; actual_owned_arg(g_tmpdir, owned, sizeof owned);
    /* R3A: only validated==1 (observation succeeded AND outcome successful)
     * maps to completion_observed=1. Observation failure (-1) and observed
     * unsuccessful (0) both map to completion_observed=0. */
    int rc = spawn_role("receiver", g_tmpdir, "42", validated == 1 ? "1" : "0", owned);
    cleanup_tmpdir();
    if (validated != 1 || rc != 0) return 1;
    return verify_cleanup();
}

/* Control 8: logical-record preservation at receiving boundary (content). */
static int control_preservation(void) {
    if (make_tmpdir()) return 1;
    int prc = spawn_role("producer", g_tmpdir, "42", "1048576", NULL);
    if (prc != 0) { cleanup_tmpdir(); return 1; }
    int validated = validate_completion_outcome(g_tmpdir, 42, prc);
    char owned[32]; actual_owned_arg(g_tmpdir, owned, sizeof owned);
    /* R3A: only validated==1 (observation succeeded AND outcome successful)
     * maps to completion_observed=1. Observation failure (-1) and observed
     * unsuccessful (0) both map to completion_observed=0. */
    int rc = spawn_role("receiver", g_tmpdir, "42", validated == 1 ? "1" : "0", owned);
    cleanup_tmpdir();
    if (validated != 1 || rc != 0) return 1;
    return verify_cleanup();
}

/* Control 9 (R3-A): completion observation gating. A valid artifact exists,
 * but the supervisor obtains a failed completion outcome (synthetic outcome
 * substitution, producer_rc=2). The supervisor must NOT report completion;
 * the receiver must refuse with completion_not_observed (exit 12). */
static int control_completion_validation(void) {
    if (make_tmpdir()) return 1;
    int prc = spawn_role("producer", g_tmpdir, "42", "1048576", NULL);
    if (prc != 0) { cleanup_tmpdir(); return 1; }
    int validated = validate_completion_outcome(g_tmpdir, 42, 2);
    char owned[32]; actual_owned_arg(g_tmpdir, owned, sizeof owned);
    /* R3A: only validated==1 (observation succeeded AND outcome successful)
     * maps to completion_observed=1. Observation failure (-1) and observed
     * unsuccessful (0) both map to completion_observed=0. */
    int rc = spawn_role("receiver", g_tmpdir, "42", validated == 1 ? "1" : "0", owned);
    cleanup_tmpdir();
    if (validated != 0 || rc != 12) return 1;
    return verify_cleanup();
}

/* Control 10 (R3-C): content-discrimination. Alter one event's task_state and
 * re-sign the integrity checksum so declared lengths, sections and checksum
 * still pass; ONLY logical-record content comparison can detect it. The
 * receiver must refuse with record_content_mismatch (exit 15). */
static int control_record_content(void) {
    if (make_tmpdir()) return 1;
    int prc = spawn_role("producer", g_tmpdir, "42", "1048576", NULL);
    if (prc != 0) { cleanup_tmpdir(); return 1; }
    char path[4096]; snprintf(path, sizeof path, "%s/evidence.bin", g_tmpdir);
    int fd = open(path, O_RDWR);
    if (fd < 0) { cleanup_tmpdir(); return 1; }
    struct stat st;
    if (fstat(fd, &st) != 0) { close(fd); cleanup_tmpdir(); return 1; }
    size_t sz = (size_t)st.st_size;
    uint8_t *buf = malloc(sz ? sz : 1);
    if (!buf) { close(fd); cleanup_tmpdir(); return 1; }
    if (read(fd, buf, sz) != (ssize_t)sz) {
        close(fd); free(buf); cleanup_tmpdir(); return 1;
    }
    close(fd);
    c30e_coop_transfer_header hdr;
    memcpy(&hdr, buf, sizeof hdr);
    const uint8_t *blob = buf + sizeof hdr;
    size_t events_off = C30E_COOP_BLOB_MANIFEST_OFFSET
        + sizeof(c30e_cctv_run_manifest)
        + sizeof(c30e_cctv_stats)
        + sizeof(c30e_cctv_capture_scope);
    size_t state_off = sizeof hdr + events_off + sizeof(c30e_cctv_event_header);
    if (state_off >= sz) { free(buf); cleanup_tmpdir(); return 1; }
    uint8_t wrong = (kReferenceTaskStates[0] == 9u) ? 8u : 9u;
    buf[state_off] = wrong; /* first record's task_state */
    hdr.integrity_checksum = fixture_checksum(&hdr, blob, (size_t)hdr.declared_blob_size);
    memcpy(buf, &hdr, sizeof hdr);
    fd = open(path, O_WRONLY | O_TRUNC);
    if (fd < 0) { free(buf); cleanup_tmpdir(); return 1; }
    if (write(fd, buf, sz) != (ssize_t)sz) {
        close(fd); free(buf); cleanup_tmpdir(); return 1;
    }
    close(fd); free(buf);
    char owned[32]; actual_owned_arg(g_tmpdir, owned, sizeof owned);
    int rc = spawn_role("receiver", g_tmpdir, "42", "1", owned);
    cleanup_tmpdir();
    if (rc != 15) return 1;
    return verify_cleanup();
}

/* Control 11 (R3A): observation failure vs observed unsuccessful outcome.
 * The artifact is removed before supervisor validation, so the observation
 * operation FAILS (validated == -1). This is DISTINCT from control 9's
 * observed unsuccessful producer outcome (validated == 0). Neither may be
 * reported as successful completion (validated == 1). */
static int control_observation_failure(void) {
    if (make_tmpdir()) return 1;
    int prc = spawn_role("producer", g_tmpdir, "42", "1048576", NULL);
    if (prc != 0) { cleanup_tmpdir(); return 1; }
    /* Remove the artifact so the supervisor's observation operation fails. */
    char path[4096]; snprintf(path, sizeof path, "%s/evidence.bin", g_tmpdir);
    unlink(path);
    int validated = validate_completion_outcome(g_tmpdir, 42, prc);
    cleanup_tmpdir();
    /* Observation failure (-1), NOT observed unsuccessful (0), NOT success (1). */
    if (validated != -1) return 1;
    return 0;
}

/* Control 12 (R3B): spawn_role observation boundary. Verifies that spawn_role
 * returns the actual observed exit code of the cooperating fixture component,
 * not a default success value. The producer with insufficient capacity (128
 * bytes) exits with code 2; spawn_role must return 2, not 0. This demonstrates
 * that the supervisor's observation of the intended component succeeded and
 * the resulting status is correctly interpreted. Observation failure (waitpid
 * failure) is handled separately and returns 1 (infrastructure failure), not 0. */
static int control_spawn_observation_boundary(void) {
    if (make_tmpdir()) return 1;
    /* Producer with insufficient capacity exits with code 2. */
    int prc = spawn_role("producer", g_tmpdir, "42", "128", NULL);
    cleanup_tmpdir();
    /* spawn_role must return the actual observed exit code (2), not 0. */
    if (prc != 2) return 1;
    return 0;
}

static int role_supervisor(void) {
    run_control("normal_cooperative_exchange", control_normal);
    run_control("incomplete_evidence_refusal", control_incomplete);
    run_control("attempt_mismatch_refusal", control_attempt_binding); /* R3-D */
    run_control("unavailable_completion_refusal", control_completion);
    run_control("aggregate_ceiling_refusal", control_aggregate);
    run_control("insufficient_capacity_refusal", control_capacity);
    run_control("normal_resource_release", control_release);
    run_control("logical_record_preservation", control_preservation);
    run_control("completion_validation_gating", control_completion_validation); /* R3-A */
    run_control("record_content_mismatch_refusal", control_record_content);     /* R3-C */
    run_control("observation_failure_distinction", control_observation_failure); /* R3A */
    run_control("spawn_observation_boundary", control_spawn_observation_boundary); /* R3B */
    printf("TOTAL %d FAILURES %d\n", g_total, g_failures);
    return g_failures == 0 ? 0 : 1;
}

int main(int argc, char **argv) {
    if (argc >= 2 && strcmp(argv[1], "producer") == 0) {
        uint64_t attempt = argc >= 4 ? strtoull(argv[3], NULL, 10) : 42;
        size_t cap = argc >= 5 ? (size_t)strtoull(argv[4], NULL, 10) : 1048576;
        return role_producer(argv[2], attempt, cap);
    }
    if (argc >= 2 && strcmp(argv[1], "receiver") == 0) {
        uint64_t attempt = argc >= 4 ? strtoull(argv[3], NULL, 10) : 42;
        int obs = argc >= 5 ? atoi(argv[4]) : 1;
        uint64_t owned = argc >= 6 ? strtoull(argv[5], NULL, 10) : 0;
        return role_receiver(argv[2], attempt, obs, owned);
    }
    if (argc >= 2 && strcmp(argv[1], "supervisor") == 0) {
        g_exe = argc >= 3 ? argv[2] : argv[0];
        return role_supervisor();
    }
    printf("usage: fixture <producer|receiver|supervisor> <exe_path> ...\n");
    return 1;
}
