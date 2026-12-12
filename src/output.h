#ifndef WAKECHECK_OUTPUT_H
#define WAKECHECK_OUTPUT_H

#include "measurement.h"
#include <sys/utsname.h>

#define WC_VERSION "1.0.0"

struct wc_metadata {
    struct utsname os;
    long cpus_online;
    int policy, priority;
    uint64_t clock_resolution_ns;
    int clock_resolution_known;
};

void wc_read_metadata(struct wc_metadata *meta);
int wc_write_outputs(const char *csv, const char *json,
                     const struct wc_measurement *run,
                     const struct wc_statistics *stats,
                     const struct wc_metadata *meta, int verdict);
int wc_print_summary(const struct wc_measurement *run,
                     const struct wc_statistics *stats,
                     const struct wc_metadata *meta, int verdict);

#endif
