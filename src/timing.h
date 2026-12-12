#ifndef WAKECHECK_TIMING_H
#define WAKECHECK_TIMING_H

#include <stddef.h>
#include <stdint.h>
#include <time.h>

#define WC_NS_PER_SEC UINT64_C(1000000000)

int wc_timespec_ns(const struct timespec *ts, uint64_t *ns);
int wc_ns_timespec(uint64_t ns, struct timespec *ts);
int wc_add(uint64_t a, uint64_t b, uint64_t *sum);
uint64_t wc_lateness(uint64_t deadline, uint64_t wake);
uint64_t wc_skipped(uint64_t lateness, uint64_t period, uint64_t remaining);
int wc_over_budget(uint64_t lateness, uint64_t budget);
size_t wc_p99_index(size_t count);
int wc_result(size_t over_budget, uint64_t skipped);
int wc_parse_uint(const char *text, uint64_t max, uint64_t *value);

#endif
