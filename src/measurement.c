#include "measurement.h"
#include "platform.h"
#include "timing.h"

#include <errno.h>
#include <stdlib.h>

uint64_t wc_deadline(const struct wc_measurement *run, uint32_t release)
{
    /* wc_measure checks the final deadline before any release is armed. */
    return run->epoch + run->period_ns * release;
}

const char *wc_measure(struct wc_measurement *run, int *error)
{
    uint64_t end;
    uint32_t release = 1;
    struct timespec last_deadline;

    *error = wc_now(&run->epoch);
    if (*error)
        return "read schedule epoch";
    if (wc_add(run->epoch, run->period_ns * run->requested, &end) != 0 ||
        wc_ns_timespec(end, &last_deadline) != 0) {
        *error = EOVERFLOW;
        return "schedule horizon";
    }
    while (release <= run->requested) {
        uint64_t deadline = wc_deadline(run, release);
        uint64_t now;
        *error = wc_now(&now);
        if (*error)
            return "read time before sleep";
        if (now >= deadline) {
            uint32_t missed = (uint32_t)wc_skipped(now - deadline, run->period_ns,
                                                  run->requested - release) + 1;
            run->skipped_before += missed;
            release += missed;
            if (release > run->requested)
                break;
            deadline = wc_deadline(run, release);
        }
        *error = wc_sleep_until(deadline);
        if (*error)
            return "sleep until deadline";
        *error = wc_now(&now);
        if (*error)
            return "read wake timestamp";
        if (now < deadline)
            return "sleep returned before its deadline";

        struct wc_sample *sample = &run->samples[run->count++];
        sample->wake = now;
        sample->release = release;
        release += 1 + (uint32_t)wc_skipped(now - deadline, run->period_ns,
                                             run->requested - release);
    }
    return NULL;
}

static int compare_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static uint64_t percentile(const uint64_t *sorted, size_t count, size_t percent)
{
    /* ceil(percent * count / 100), with count bounded by WC_MAX_RELEASES. */
    return sorted[(percent * count + 99) / 100 - 1];
}

int wc_summarize(const struct wc_measurement *run, struct wc_statistics *stats)
{
    size_t count = run->count;
    uint64_t sum = 0;
    int sum_overflow = 0;
    uint32_t last = 0;
    uint64_t *sorted;
    *stats = (struct wc_statistics){ .skipped = run->requested - (uint32_t)count };
    if (!count) {
        stats->longest_skip = stats->skipped;
        return 0;
    }
    if (count > SIZE_MAX / sizeof(*sorted))
        return -1;
    sorted = malloc(count * sizeof(*sorted));
    if (!sorted)
        return -1;
    for (size_t i = 0; i < count; ++i) {
        const struct wc_sample *sample = &run->samples[i];
        uint32_t gap = sample->release - last - 1;
        uint64_t late = sample->wake - wc_deadline(run, sample->release);
        if (gap > stats->longest_skip)
            stats->longest_skip = gap;
        last = sample->release;
        sorted[i] = late;
        stats->over_budget += (size_t)wc_over_budget(late, run->budget_ns);
        if (wc_add(sum, late, &sum) != 0)
            sum_overflow = 1;
    }
    if (run->requested - last > stats->longest_skip)
        stats->longest_skip = run->requested - last;
    if (sum_overflow) {
        /* Split each term by the divisor. Both accumulators fit in uint64_t. */
        uint64_t quotient = 0, remainder = 0;
        for (size_t i = 0; i < count; ++i) {
            quotient += sorted[i] / count;
            remainder += sorted[i] % count;
        }
        stats->mean = quotient + remainder / count;
    } else {
        stats->mean = sum / count;
    }
    qsort(sorted, count, sizeof(*sorted), compare_u64);
    stats->minimum = sorted[0];
    stats->p50 = percentile(sorted, count, 50);
    stats->p90 = percentile(sorted, count, 90);
    stats->p95 = percentile(sorted, count, 95);
    stats->p99 = sorted[wc_p99_index(count)];
    stats->maximum = sorted[count - 1];
    free(sorted);
    return 0;
}
