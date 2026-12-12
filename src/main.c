#include "measurement.h"
#include "output.h"
#include "timing.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(FILE *out)
{
    fprintf(out, "Usage: qnx-wakecheck [--period-ms 10] [--budget-us 1000] "
                 "[--samples 1000] [--csv FILE] [--json FILE]\n"
                 "Integer limits: period 1..60000 ms, budget 0..60000000 us, "
                 "scheduled releases 1..1000000, total schedule <= 1 hour.\n");
}

int main(int argc, char **argv)
{
    uint64_t period_ms = 10, budget_us = 1000, requested = 1000;
    struct wc_measurement run = {0};
    struct wc_statistics stats;
    struct wc_metadata meta;
    const char *csv = NULL, *json = NULL, *message;
    int error, result = 2;
    unsigned seen = 0;

    /* A closed output pipe is an output error, not a signal-derived exit code. */
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("cannot configure output error handling");
        return 2;
    }
    for (int i = 1; i < argc; ++i) {
        uint64_t *destination, limit;
        unsigned bit;
        if (strcmp(argv[i], "--help") == 0 && argc == 2) {
            usage(stdout);
            return fflush(stdout) == EOF || ferror(stdout) ? 2 : 0;
        }
        if (strcmp(argv[i], "--version") == 0 && argc == 2) {
            puts("qnx-wakecheck " WC_VERSION);
            return fflush(stdout) == EOF || ferror(stdout) ? 2 : 0;
        }
        if (strcmp(argv[i], "--period-ms") == 0) {
            destination = &period_ms; limit = 60000; bit = 1;
        } else if (strcmp(argv[i], "--budget-us") == 0) {
            destination = &budget_us; limit = 60000000; bit = 2;
        } else if (strcmp(argv[i], "--samples") == 0) {
            destination = &requested; limit = WC_MAX_RELEASES; bit = 4;
        } else if (strcmp(argv[i], "--csv") == 0 || strcmp(argv[i], "--json") == 0) {
            const char **path = strcmp(argv[i], "--csv") == 0 ? &csv : &json;
            if (*path || ++i >= argc || argv[i][0] == '\0')
                goto invalid;
            *path = argv[i];
            continue;
        } else if (strcmp(argv[i], "--priority") == 0 || strcmp(argv[i], "--policy") == 0) {
            fprintf(stderr, "configuration error: scheduling overrides are unsupported; using the inherited policy and priority requires omitting these options\n");
            return 2;
        } else {
            goto invalid;
        }
        if ((seen & bit) || ++i >= argc || wc_parse_uint(argv[i], limit, destination) != 0)
            goto invalid;
        seen |= bit;
    }
    if (!period_ms || !requested || period_ms * requested > WC_MAX_DURATION_NS / 1000000)
        goto invalid;
    if (csv && json && strcmp(csv, json) == 0) {
        fprintf(stderr, "output error: CSV and JSON require distinct destinations\n");
        return 2;
    }
    run.period_ns = period_ms * UINT64_C(1000000);
    run.budget_ns = budget_us * UINT64_C(1000);
    run.requested = (uint32_t)requested;
    if (requested > SIZE_MAX / sizeof(*run.samples))
        goto invalid;
    run.samples = malloc((size_t)requested * sizeof(*run.samples));
    if (!run.samples) {
        fprintf(stderr, "measurement error: allocation failed\n");
        return 2;
    }
    /* Touch sample storage before the epoch. Volatile keeps the stores observable. */
    volatile struct wc_sample *storage = run.samples;
    for (size_t i = 0; i < run.requested; ++i)
        storage[i].release = 0;

    wc_read_metadata(&meta);
    message = wc_measure(&run, &error);
    if (message) {
        fprintf(stderr, "measurement error: %s%s%s\n", message,
                error ? ": " : "", error ? strerror(error) : "");
        goto done;
    }
    if (wc_summarize(&run, &stats) != 0) {
        fprintf(stderr, "measurement error: statistics allocation failed\n");
        goto done;
    }
    int verdict = wc_result(stats.over_budget, stats.skipped);
    if (wc_write_outputs(csv, json, &run, &stats, &meta, verdict) != 0)
        goto done;
    if (wc_print_summary(&run, &stats, &meta, verdict) != 0) {
        fprintf(stderr, "output error: cannot write stdout\n");
        goto done;
    }
    result = verdict;
done:
    free(run.samples);
    return result;
invalid:
    fprintf(stderr, "invalid input\n");
    usage(stderr);
    return 2;
}
