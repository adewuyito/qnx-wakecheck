#include "timing.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <time.h>

/* Exercise the absolute POSIX path with fake APIs even on a macOS host. */
#if defined(WC_TEST_ABSOLUTE)
#undef __APPLE__
#ifndef TIMER_ABSTIME
#define TIMER_ABSTIME 1
#endif
#endif

static int clock_calls, sleep_calls, fail_clock, fail_sleep;
static int fake_clock_gettime(clockid_t clock, struct timespec *ts)
{
    assert(clock == CLOCK_MONOTONIC);
    if (fail_clock) {
        errno = EIO;
        return -1;
    }
    *ts = wc_ns_timespec(clock_calls++ == 0 ? 100 : 400);
    return 0;
}

#if defined(__APPLE__)
static int fake_nanosleep(const struct timespec *req, struct timespec *rem)
{
    assert(rem == NULL && req->tv_sec == 0);
    assert(req->tv_nsec == (sleep_calls == 0 ? 900 : 600));
    ++sleep_calls;
    if (fail_sleep || sleep_calls == 1) {
        errno = fail_sleep ? EIO : EINTR;
        return -1;
    }
    return 0;
}
#define nanosleep fake_nanosleep
#else
static int fake_clock_nanosleep(clockid_t clock, int flags,
                               const struct timespec *req, struct timespec *rem)
{
    assert(clock == CLOCK_MONOTONIC && (unsigned)flags == TIMER_ABSTIME && rem == NULL);
    assert(req->tv_sec == 0 && req->tv_nsec == 1000);
    ++sleep_calls;
    return fail_sleep ? EIO : (sleep_calls == 1 ? EINTR : 0);
}
#define clock_nanosleep fake_clock_nanosleep
#endif
#define clock_gettime fake_clock_gettime
#include "../src/platform.c"

int main(void)
{
    uint64_t now;
    assert(wc_sleep_until(1000) == 0 && sleep_calls == 2);
    clock_calls = sleep_calls = 0;
    fail_sleep = 1;
    assert(wc_sleep_until(1000) == EIO && sleep_calls == 1);
    fail_clock = 1;
    assert(wc_now(&now) == EIO);
#if defined(__APPLE__)
    assert(wc_sleep_until(1000) == EIO);
    fail_clock = fail_sleep = 0;
    clock_calls = sleep_calls = 0;
    assert(wc_sleep_until(99) == 0 && sleep_calls == 0);
#endif
    puts("PASS simulated sleep interruption retries, fixed deadline, error propagation");
    return 0;
}
