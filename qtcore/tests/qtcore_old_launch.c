#define _GNU_SOURCE 1
#include <dunit/abi_query.h>
#include <errno.h>
#include <spawn.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
int main(void)
{
    errno = 0;
    long q = syscall(SYS_ABI_QUERY, (long)DUNIT_ABI_QUERY_PROCESS_LAUNCH,
                     (long)DUNIT_PROCESS_LAUNCH_VERSION_V1);
    if (q != -1 || errno != ENOSYS) return 2;
    puts("[QTCORE-OLD] launch contract unavailable ENOSYS");
    fflush(stdout);
    char path[] = "/app/qtcore_app";
    char *args[] = {path, NULL};
    char *env[] = {NULL};
    pid_t pid;
    if (posix_spawn(&pid, path, NULL, NULL, args, env)) return 3;
    int status;
    pid_t got;
    do { got = waitpid(pid, &status, 0); } while (got < 0 && errno == EINTR);
    if (got != pid || !WIFSIGNALED(status)) return 4;
    puts("[QTCORE-OLD] ordinary child refused on old kernel");
    return 0;
}
