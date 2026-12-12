#include "timing.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    struct timespec ts = {2, 999999999};
    uint64_t value;
    assert(wc_timespec_ns(&ts, &value) == 0 && value == UINT64_C(2999999999));
    assert(wc_ns_timespec(UINT64_C(3000000001), &ts) == 0);
    assert(ts.tv_sec == 3 && ts.tv_nsec == 1);
    assert(wc_ns_timespec(UINT64_C(1000000000), &ts) == 0);
    assert(ts.tv_sec == 1 && ts.tv_nsec == 0);
    if (sizeof(time_t) == 4)
        assert(wc_ns_timespec(UINT64_C(2147483648000000000), &ts) == -1);
    ts.tv_nsec = -1;
    assert(wc_timespec_ns(&ts, &value) == -1);
    ts.tv_nsec = 1000000000;
    assert(wc_timespec_ns(&ts, &value) == -1);
    ts.tv_nsec = 0; ts.tv_sec = -1;
    assert(wc_timespec_ns(&ts, &value) == -1);
    if (sizeof(time_t) > 4) {
        ts.tv_sec = (time_t)(UINT64_MAX / WC_NS_PER_SEC + 1);
        assert(wc_timespec_ns(&ts, &value) == -1);
    }
    assert(wc_add(UINT64_MAX, 1, &value) == -1);
    assert(wc_add(UINT64_MAX - 1, 1, &value) == 0 && value == UINT64_MAX);
    assert(wc_lateness(100, 99) == 0);
    assert(wc_lateness(100, 100) == 0);
    assert(wc_lateness(100, 123) == 23);
    assert(!wc_over_budget(1000, 1000));
    assert(wc_over_budget(1001, 1000));
    assert(!wc_over_budget(0, 0));
    assert(wc_over_budget(1, 0));
    assert(wc_skipped(9, 10, 20) == 0);
    assert(wc_skipped(10, 10, 20) == 1);
    assert(wc_skipped(29, 10, 20) == 2);
    assert(wc_skipped(30, 10, 20) == 3);
    assert(wc_skipped(90, 10, 2) == 2);
    assert(wc_skipped(90, 10, 0) == 0);
    assert(wc_p99_index(1) == 0);
    assert(wc_p99_index(2) == 1);
    assert(wc_p99_index(99) == 98);
    assert(wc_p99_index(100) == 98);
    assert(wc_p99_index(101) == 99);
    assert(wc_p99_index(1000) == 989);
    assert(wc_result(0, 0) == 0);
    assert(wc_result(1, 0) == 1);
    assert(wc_result(0, 1) == 1);
    assert(wc_parse_uint("18446744073709551615", UINT64_MAX, &value) == 0 && value == UINT64_MAX);
    assert(wc_parse_uint("18446744073709551616", UINT64_MAX, &value) == -1);
    assert(wc_parse_uint("0", 0, &value) == 0 && value == 0);
    assert(wc_parse_uint("1", 0, &value) == -1);
    assert(wc_parse_uint("", 100, &value) == -1);
    assert(wc_parse_uint("-1", 100, &value) == -1);
    assert(wc_parse_uint("+1", 100, &value) == -1);
    assert(wc_parse_uint(" 1", 100, &value) == -1);
    assert(wc_parse_uint("1ms", 100, &value) == -1);
    assert(wc_parse_uint("1.0", 100, &value) == -1);
    puts("PASS timing math, normalization, overflow, equality, nearest-rank p99, skips, input");
    return 0;
}
