#include "platform.h"
#include "timing.h"

#include <errno.h>
#include <time.h>

int wc_now(uint64_t *ns)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        return errno;
    return wc_timespec_ns(&ts, ns) == 0 ? 0 : EOVERFLOW;
}

int wc_sleep_until(uint64_t deadline)
{
#if defined(__APPLE__)
    /* macOS has no clock_nanosleep. Recompute from the same monotonic deadline. */
    for (;;) {
        uint64_t now;
        struct timespec relative;
        int error = wc_now(&now);
        if (error != 0)
            return error;
        if (now >= deadline)
            return 0;
        if (wc_ns_timespec(deadline - now, &relative) != 0)
            return EOVERFLOW;
        if (nanosleep(&relative, NULL) == 0)
            return 0;
        if (errno != EINTR)
            return errno;
    }
#else
    struct timespec absolute;
    int error;
    if (wc_ns_timespec(deadline, &absolute) != 0)
        return EOVERFLOW;
    do {
        error = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &absolute, NULL);
    } while (error == EINTR);
    return error;
#endif
}

const char *wc_backend(void)
{
#if defined(__QNXNTO__)
    return "QNX: CLOCK_MONOTONIC clock_nanosleep TIMER_ABSTIME";
#elif defined(__APPLE__)
    return "macOS HOST ONLY: monotonic deadline with relative nanosleep fallback";
#else
    return "non-QNX HOST ONLY: CLOCK_MONOTONIC clock_nanosleep TIMER_ABSTIME";
#endif
}

const char *wc_target(void)
{
#if defined(__QNXNTO__)
    return "qnx";
#elif defined(__APPLE__)
    return "macos-host";
#elif defined(__linux__)
    return "linux-host";
#else
    return "posix-host";
#endif
}
