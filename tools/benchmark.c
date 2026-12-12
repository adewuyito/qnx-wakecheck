/* Local post-processing fixture, built by benchmark.py against each source tree. */
#ifdef WC_BASELINE
#define main original_cli_main
#include "main.c"
#undef main
#else
#include "output.c"
#include <stdlib.h>
#endif

enum { OBSERVATIONS = 100000 };

static uint64_t cpu_ns(void)
{
    struct timespec now;
    uint64_t ns;
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &now) != 0 || wc_timespec_ns(&now, &ns) != 0)
        exit(2);
    return ns;
}

int main(int argc, char **argv)
{
    const size_t count = OBSERVATIONS;
    const uint64_t period = UINT64_C(1000000), epoch = UINT64_C(1000000000), budget = 500000;
    uint32_t state = 1;
    uint64_t start, summary_ns, csv_ns, p99;
    size_t over;
    if (argc != 2)
        return 2;
#ifdef WC_BASELINE
    struct sample *samples = malloc(count * sizeof(*samples));
    uint64_t *sorted = malloc(count * sizeof(*sorted));
    if (!samples || !sorted)
        return 2;
#else
    struct wc_sample *samples = malloc(count * sizeof(*samples));
    if (!samples)
        return 2;
    const struct wc_measurement run = {
        .period_ns = period, .budget_ns = budget, .epoch = epoch,
        .requested = OBSERVATIONS, .count = count, .samples = samples,
    };
#endif
    for (uint32_t i = 1; i <= OBSERVATIONS; ++i) {
        state = state * UINT32_C(1664525) + UINT32_C(1013904223);
        uint64_t late = state % period;
        uint64_t deadline = epoch + i * period;
#ifdef WC_BASELINE
        samples[i - 1] = (struct sample){i, deadline, deadline + late, late, 0};
#else
        samples[i - 1] = (struct wc_sample){deadline + late, i};
#endif
    }
    start = cpu_ns();
#ifdef WC_BASELINE
    over = 0;
    for (size_t i = 0; i < count; ++i) {
        sorted[i] = samples[i].late;
        over += (size_t)wc_over_budget(sorted[i], budget);
    }
    qsort(sorted, count, sizeof(*sorted), compare_u64);
    p99 = sorted[wc_p99_index(count)];
#else
    struct wc_statistics stats;
    if (wc_summarize(&run, &stats) != 0)
        return 2;
    over = stats.over_budget;
    p99 = stats.p99;
#endif
    summary_ns = cpu_ns() - start;
    start = cpu_ns();
#ifdef WC_BASELINE
    if (write_csv(argv[1], samples, count) != 0)
        return 2;
#else
    FILE *out = fopen(argv[1], "w");
    if (!out)
        return 2;
    write_csv(out, &run);
    int failed = ferror(out);
    if (fclose(out) != 0 || failed)
        return 2;
#endif
    csv_ns = cpu_ns() - start;
#ifdef WC_BASELINE
    free(sorted);
#endif
    printf("%zu,%zu,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%zu\n",
           sizeof(*samples), sizeof(*samples) + sizeof(uint64_t), summary_ns, csv_ns, p99, over);
    free(samples);
    return 0;
}
