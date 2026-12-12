#ifndef WAKECHECK_MEASUREMENT_H
#define WAKECHECK_MEASUREMENT_H

#include <stddef.h>
#include <stdint.h>

#define WC_MAX_RELEASES UINT32_C(1000000)
#define WC_MAX_DURATION_NS UINT64_C(3600000000000)

struct wc_sample {
    uint64_t wake;
    uint32_t release;
};

struct wc_measurement {
    uint64_t period_ns, budget_ns, epoch;
    uint32_t requested, skipped_before;
    size_t count;
    struct wc_sample *samples;
};

struct wc_statistics {
    uint64_t minimum, p50, p90, p95, p99, maximum, mean;
    uint32_t skipped, longest_skip;
    size_t over_budget;
};

/* Returns an error message on failure, and NULL on success. */
const char *wc_measure(struct wc_measurement *run, int *error);
int wc_summarize(const struct wc_measurement *run, struct wc_statistics *stats);
uint64_t wc_deadline(const struct wc_measurement *run, uint32_t release);

#endif
