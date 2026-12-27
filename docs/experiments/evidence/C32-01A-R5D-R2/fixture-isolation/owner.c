
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "c31_fixture_file.h"
int main(void) {
    if (fixture_container_init()) return 2;
    struct stat st;
    if (stat(g_fixture_dir, &st) || (st.st_mode & 0777) != 0700) return 3;
    FILE *f = fopen(g_container_path, "wb");
    if (!f || fixture_writer_close(f)) return 4;
    pid_t child = fork();
    if (child < 0) return 5;
    if (!child) { fixture_container_cleanup(); exit(0); }
    int status;
    if (waitpid(child, &status, 0) != child || status) return 6;
    if (access(g_container_path, F_OK)) return 7;
    fixture_container_cleanup();
    fixture_container_cleanup(); /* idempotent */
    return 0;
}
