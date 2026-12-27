/* Qualification only. Every exec owns a private directory; fork-only children
 * may read it but must never remove their parent's files. */
#ifndef C31_FIXTURE_FILE_H
#define C31_FIXTURE_FILE_H
#include <sys/stat.h>

static char g_fixture_dir[512];
static char g_container_path[600];
static pid_t g_fixture_owner;

static void fixture_container_cleanup(void) {
    if (g_fixture_owner != getpid()) return;
    if (g_container_path[0] && unlink(g_container_path) && errno != ENOENT)
        perror("fixture unlink");
    if (g_fixture_dir[0] && rmdir(g_fixture_dir) && errno != ENOENT)
        perror("fixture rmdir");
    g_container_path[0] = g_fixture_dir[0] = 0;
}

static int fixture_container_init(void) {
    if (g_container_path[0]) return 0;
    const char *base = getenv("TMPDIR");
    if (!base || !*base) base = "/tmp";
    int n = snprintf(g_fixture_dir, sizeof g_fixture_dir,
                     "%s/c31-fixture-XXXXXX", base);
    if (n < 0 || (size_t)n >= sizeof g_fixture_dir) return -1;
    if (!mkdtemp(g_fixture_dir)) { g_fixture_dir[0] = 0; return -1; }
    g_fixture_owner = getpid();
    if (atexit(fixture_container_cleanup)) {
        fixture_container_cleanup();
        return -1;
    }
    n = snprintf(g_container_path, sizeof g_container_path,
                 "%s/synthetic.gguf", g_fixture_dir);
    if (n < 0 || (size_t)n >= sizeof g_container_path) {
        fixture_container_cleanup();
        return -1;
    }
    fprintf(stderr, "fixture_owned pid=%ld path=%s\n",
            (long)g_fixture_owner, g_container_path);
    return 0;
}

/* A new, private directory never contains a preexisting fixture. */
static int fixture_container_already_present(void) { return 0; }

/* Flush detects buffered short writes as well as errors from the writer. */
static int fixture_writer_close(FILE *f) {
    int bad = ferror(f);
    if (fflush(f)) bad = 1;
    if (fclose(f)) bad = 1;
    return bad ? -1 : 0;
}

/* Deliberate failure controls, applied to this process's own file only.
 * Called at the actual setup boundary, before model/cache initialization. */
static void fixture_setup_control(void) {
    static int applied;
    const char *mode = getenv("COLI_C31_FIXTURE_INVALID");
    if (applied++ || !mode || !*mode) return;
    if (g_fixture_owner != getpid()) exit(2);
    if (!strcmp(mode, "truncated")) {
        if (truncate(g_container_path, 512)) { perror("fixture truncate"); exit(2); }
    } else if (!strcmp(mode, "invalid")) {
        FILE *f = fopen(g_container_path, "wb");
        if (!f) { perror("fixture invalid fopen"); exit(2); }
        int bad = fwrite("BAD!", 1, 4, f) != 4;
        if (fixture_writer_close(f) || bad) exit(2);
    } else {
        fprintf(stderr, "unknown fixture failure control\n");
        exit(2);
    }
}
#endif
