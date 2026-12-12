#include "timing.h"

int wc_timespec_ns(const struct timespec *ts, uint64_t *ns)
{
    uint64_t seconds;
    if (ts->tv_sec < 0 || ts->tv_nsec < 0 || ts->tv_nsec >= 1000000000L)
        return -1;
    seconds = (uint64_t)ts->tv_sec;
    if (seconds > (UINT64_MAX - (uint64_t)ts->tv_nsec) / WC_NS_PER_SEC)
        return -1;
    *ns = seconds * WC_NS_PER_SEC + (uint64_t)ts->tv_nsec;
    return 0;
}

int wc_ns_timespec(uint64_t ns, struct timespec *ts)
{
    uint64_t seconds = ns / WC_NS_PER_SEC;
    time_t converted = (time_t)seconds;
    if (converted < 0 || (uint64_t)converted != seconds)
        return -1;
    ts->tv_sec = converted;
    ts->tv_nsec = (long)(ns % WC_NS_PER_SEC);
    return 0;
}

int wc_add(uint64_t a, uint64_t b, uint64_t *sum)
{
    if (b > UINT64_MAX - a)
        return -1;
    *sum = a + b;
    return 0;
}

uint64_t wc_lateness(uint64_t deadline, uint64_t wake)
{
    return wake > deadline ? wake - deadline : 0;
}

uint64_t wc_skipped(uint64_t lateness, uint64_t period, uint64_t remaining)
{
    if (lateness < period || remaining == 0)
        return 0;
    uint64_t crossed = lateness / period;
    return crossed < remaining ? crossed : remaining;
}

int wc_over_budget(uint64_t lateness, uint64_t budget)
{
    return lateness > budget;
}

size_t wc_p99_index(size_t count)
{
    /* ceil(0.99 * count) - 1 == count - floor(count / 100) - 1. */
    return count - count / 100 - 1;
}

int wc_result(size_t over_budget, uint64_t skipped)
{
    return over_budget != 0 || skipped != 0 ? 1 : 0;
}

int wc_parse_uint(const char *text, uint64_t max, uint64_t *value)
{
    uint64_t n = 0;
    if (*text == '\0')
        return -1;
    for (; *text; ++text) {
        unsigned digit;
        if (*text < '0' || *text > '9')
            return -1;
        digit = (unsigned)(*text - '0');
        if (digit > max || n > (max - digit) / 10)
            return -1;
        n = n * 10 + digit;
    }
    *value = n;
    return 0;
}
