/* Model-free host mechanism probe, NOT an integrated lifecycle redesign.
 * Only the direct child created here is a signal target. A pipe transfers its
 * self-obtained task audit token; never derive a token from an arbitrary PID.
 * Both processes have watchdogs. No model, debugger attach, or external target.
 */
#include <errno.h>
#include <libproc.h>
#include <mach/mach.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/event.h>
#include <sys/wait.h>
#include <unistd.h>

int main(int argc, char **argv) {
    alarm(8);
    /* Harmless separate launch target for a bounded LLDB SBProcess.Kill probe. */
    if (argc == 2 && strcmp(argv[1], "--debugger-child") == 0) {
        sleep(3);
        return 0;
    }
    int fd[2];
    if (pipe(fd) != 0) return 2;
    pid_t child = fork();
    if (child < 0) return 3;
    if (child == 0) {
        close(fd[0]);
        alarm(5);
        audit_token_t token = {{0}};
        mach_msg_type_number_t count = TASK_AUDIT_TOKEN_COUNT;
        kern_return_t kr = task_info(mach_task_self(), TASK_AUDIT_TOKEN,
                                    (task_info_t)&token, &count);
        if (kr != KERN_SUCCESS || count != TASK_AUDIT_TOKEN_COUNT) _exit(4);
        if (write(fd[1], &token, sizeof(token)) != sizeof(token)) _exit(5);
        close(fd[1]);
        for (;;) pause();
    }
    close(fd[1]);
    audit_token_t token = {{0}};
    ssize_t n = read(fd[0], &token, sizeof(token));
    close(fd[0]);
    if (n != sizeof(token)) { waitpid(child, NULL, 0); return 6; }
    int kq = kqueue();
    struct kevent change, event;
    EV_SET(&change, child, EVFILT_PROC, EV_ADD | EV_ONESHOT,
           NOTE_EXIT | NOTE_EXITSTATUS, 0, NULL);
    struct timespec zero = {0, 0}, bound = {2, 0};
    int added = kevent(kq, &change, 1, NULL, 0, &zero);
    audit_token_t wrong = token;
    wrong.val[7] ^= 0x40000000u; /* same PID, different pidversion */
    errno = 0;
    int stale = proc_signal_with_audittoken(&wrong, SIGTERM);
    int stale_errno = errno;
    int before_status = 0;
    pid_t before = waitpid(child, &before_status, WNOHANG);
    int exact = proc_signal_with_audittoken(&token, SIGTERM);
    int received = added == 0 ? kevent(kq, NULL, 0, &event, 1, &bound) : -1;
    int status = 0;
    pid_t reaped = before == 0 ? waitpid(child, &status, 0) : before;
    close(kq);
    /* Unlike kill(2), libproc returns the errno VALUE on failure. */
    int rejected = stale == ESRCH && before == 0;
    int terminated = exact == 0 && reaped == child &&
                     WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM;
    int exit_seen = received == 1 && event.ident == (uintptr_t)child &&
                    (event.fflags & NOTE_EXIT);
    printf("{\"wrong_pidversion_rejected\":%s,\"wrong_token_return\":%d,"
           "\"wrong_token_errno\":%d,"
           "\"exact_token_terminated_own_child\":%s,\"kqueue_exit_seen\":%s,"
           "\"direct_child_reaped\":%s,\"external_process_signals\":0}\n",
           rejected ? "true" : "false", stale, stale_errno,
           terminated ? "true" : "false", exit_seen ? "true" : "false",
           reaped == child ? "true" : "false");
    return rejected && terminated && exit_seen ? 0 : 1;
}
