#include "platform.h"
#include "timing.h"

#include <errno.h>
#include <inttypes.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <sys/sysctl.h>
#endif

struct sample {
    uint64_t release, deadline, wake, late, skipped;
};

static void usage(FILE *out)
{
    fprintf(out, "Usage: qnx-wakecheck [--period-ms 10] [--budget-us 1000] "
                 "[--samples 1000] [--csv FILE]\n"
                 "Integer limits: period 1..60000 ms, budget 0..60000000 us, "
                 "scheduled releases 1..1000000, total schedule <= 1 hour.\n");
}

static int compare_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static int write_csv(const char *path, const struct sample *samples, size_t count)
{
    FILE *out = fopen(path, "w");
    size_t i;
    int failed;
    if (out == NULL)
        return -1;
    fprintf(out, "release_index,deadline_ns,wake_ns,lateness_ns,skipped_after\n");
    for (i = 0; i < count; ++i) {
        const struct sample *s = &samples[i];
        fprintf(out, "%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",
                s->release, s->deadline, s->wake, s->late, s->skipped);
    }
    failed = ferror(out);
    if (fclose(out) != 0)
        failed = 1;
    return failed ? -1 : 0;
}

int main(int argc, char **argv)
{
    uint64_t period_ms = 10, budget_us = 1000, requested = 1000;
    uint64_t period, budget, epoch, deadline, horizon;
    uint64_t release = 0, skipped = 0, skipped_before = 0;
    size_t count = 0, over = 0, i;
    struct sample *samples = NULL;
    uint64_t *sorted = NULL;
    const char *csv = NULL;
    struct utsname os;
    struct sched_param scheduling;
    struct timespec resolution;
    long cpus;
    int policy = -1, error, result = 2;
    unsigned seen = 0;

    for (i = 1; i < (size_t)argc; ++i) {
        uint64_t *destination, limit;
        unsigned bit;
        if (strcmp(argv[i], "--help") == 0 && argc == 2) {
            usage(stdout);
            return fflush(stdout) == 0 ? 0 : 2;
        }
        if (strcmp(argv[i], "--period-ms") == 0) {
            destination = &period_ms; limit = 60000; bit = 1;
        } else if (strcmp(argv[i], "--budget-us") == 0) {
            destination = &budget_us; limit = 60000000; bit = 2;
        } else if (strcmp(argv[i], "--samples") == 0) {
            destination = &requested; limit = 1000000; bit = 4;
        } else if (strcmp(argv[i], "--csv") == 0) {
            if ((seen & 8) || ++i >= (size_t)argc || argv[i][0] == '\0')
                goto invalid;
            seen |= 8;
            csv = argv[i];
            continue;
        } else {
            goto invalid;
        }
        if ((seen & bit) || ++i >= (size_t)argc ||
            wc_parse_uint(argv[i], limit, destination) != 0)
            goto invalid;
        seen |= bit;
    }
    if (period_ms == 0 || requested == 0 || period_ms * requested > 3600000)
        goto invalid;
    period = period_ms * UINT64_C(1000000);
    budget = budget_us * UINT64_C(1000);
    samples = calloc((size_t)requested, sizeof(*samples));
    sorted = calloc((size_t)requested, sizeof(*sorted));
    if (!samples || !sorted) {
        fprintf(stderr, "measurement error: allocation failed\n");
        goto done;
    }
    /* Touch sample storage before the schedule starts. No I/O in the loop. */
    for (i = 0; i < (size_t)requested; ++i)
        samples[i].release = (uint64_t)i + 1;
#if defined(__APPLE__)
    {
        int logical_cpus;
        size_t length = sizeof(logical_cpus);
        cpus = sysctlbyname("hw.logicalcpu", &logical_cpus, &length, NULL, 0) == 0
            ? logical_cpus : -1;
    }
#else
    cpus = sysconf(_SC_NPROCESSORS_ONLN);
#endif
    error = pthread_getschedparam(pthread_self(), &policy, &scheduling);
    if (uname(&os) != 0 || cpus < 1 || policy < 0 ||
        error != 0 ||
        clock_getres(CLOCK_MONOTONIC, &resolution) != 0) {
        fprintf(stderr, "measurement error: cannot read environment: %s\n",
                strerror(error != 0 ? error : errno));
        goto done;
    }
    error = wc_now(&epoch);
    if (error || wc_add(epoch, period * requested, &horizon) != 0) {
        fprintf(stderr, "measurement error: clock read or schedule overflow\n");
        goto done;
    }
    deadline = epoch + period;
    while (release < requested) {
        uint64_t now, late, missed;
        struct sample *s;
        error = wc_now(&now);
        if (error)
            goto clock_error;
        /* Releases already due before sleeping were never attempted as wakes. */
        if (now >= deadline) {
            missed = wc_skipped(now - deadline, period, requested - release - 1) + 1;
            skipped += missed;
            skipped_before += missed;
            release += missed;
            if (release == requested)
                break;
            deadline += missed * period;
        }
        error = wc_sleep_until(deadline);
        if (error)
            goto clock_error;
        error = wc_now(&now); /* First operation after the successful wake. */
        if (error)
            goto clock_error;
        if (now < deadline) {
            fprintf(stderr, "measurement error: sleep returned before its deadline\n");
            goto done;
        }
        late = wc_lateness(deadline, now);
        missed = wc_skipped(late, period, requested - release - 1);
        s = &samples[count++];
        s->release = release + 1;
        s->deadline = deadline;
        s->wake = now;
        s->late = late;
        s->skipped = missed;
        skipped += missed;
        release += 1 + missed;
        if (release < requested)
            deadline += (1 + missed) * period;
    }
    for (i = 0; i < count; ++i) {
        sorted[i] = samples[i].late;
        over += (size_t)wc_over_budget(sorted[i], budget);
    }
    qsort(sorted, count, sizeof(*sorted), compare_u64);
    if (csv && write_csv(csv, samples, count) != 0) {
        fprintf(stderr, "measurement error: cannot write CSV %s\n", csv);
        goto done;
    }
    result = wc_result(over, skipped);
    printf("QNX Wakecheck 0.1.0\nbackend=%s\n", wc_backend());
    printf("build_compiler=%s\n", __VERSION__);
    printf("os=%s release=%s version=%s machine=%s\n", os.sysname, os.release, os.version, os.machine);
    printf("cpus_online=%ld scheduling_policy=%d scheduling_priority=%d\n",
           cpus, policy, scheduling.sched_priority);
    printf("clock_resolution_ns=%" PRIu64 "\n",
           (uint64_t)resolution.tv_sec * WC_NS_PER_SEC + (uint64_t)resolution.tv_nsec);
    printf("period_ms=%" PRIu64 " budget_us=%" PRIu64 " scheduled_releases=%" PRIu64 "\n",
           period_ms, budget_us, requested);
    printf("sample_count=%zu skipped_releases=%" PRIu64 " skipped_before_sleep=%" PRIu64 "\n",
           count, skipped, skipped_before);
    if (count)
        printf("p99_lateness_ns=%" PRIu64 " max_lateness_ns=%" PRIu64 "\n",
               sorted[wc_p99_index(count)], sorted[count - 1]);
    else
        printf("p99_lateness_ns=unavailable max_lateness_ns=unavailable\n");
    printf("over_budget=%zu result=%s\n", over, result ? "FAIL" : "PASS");
    if (fflush(stdout) != 0)
        result = 2;
    goto done;

clock_error:
    fprintf(stderr, "measurement error: %s\n", strerror(error));
done:
    free(sorted);
    free(samples);
    return result;
invalid:
    fprintf(stderr, "invalid input\n");
    usage(stderr);
    return 2;
}
