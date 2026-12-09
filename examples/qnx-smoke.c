#ifndef __QNXNTO__
#error This smoke sample must be built for and executed on QNX.
#endif

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/utsname.h>
#include <time.h>

int main(void)
{
    struct utsname os;
    struct timespec deadline, woke;
    int error;
    if (uname(&os) || clock_gettime(CLOCK_MONOTONIC, &deadline))
        return 2;
    deadline.tv_nsec += 10000000;
    if (deadline.tv_nsec >= 1000000000) {
        ++deadline.tv_sec;
        deadline.tv_nsec -= 1000000000;
    }
    do {
        error = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &deadline, NULL);
    } while (error == EINTR);
    if (error || clock_gettime(CLOCK_MONOTONIC, &woke)) {
        fprintf(stderr, "smoke failed: %s\n", error ? strerror(error) : strerror(errno));
        return 2;
    }
    printf("QNX runtime smoke: %s %s %s %s\n", os.sysname, os.release, os.version, os.machine);
    printf("deadline=%lld.%09ld wake=%lld.%09ld\n",
           (long long)deadline.tv_sec, deadline.tv_nsec, (long long)woke.tv_sec, woke.tv_nsec);
    return fflush(stdout) == 0 ? 0 : 2;
}
