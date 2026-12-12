#include "output.h"
#include "platform.h"
#include "timing.h"

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <sys/sysctl.h>
#endif

void wc_read_metadata(struct wc_metadata *meta)
{
    struct sched_param params;
    struct timespec resolution;
    *meta = (struct wc_metadata){ .cpus_online = -1, .policy = -1, .priority = -1 };
    if (uname(&meta->os) != 0)
        memset(&meta->os, 0, sizeof(meta->os));
#if defined(__APPLE__)
    int cpus;
    size_t size = sizeof(cpus);
    if (sysctlbyname("hw.logicalcpu", &cpus, &size, NULL, 0) == 0)
        meta->cpus_online = cpus;
#else
    meta->cpus_online = sysconf(_SC_NPROCESSORS_ONLN);
#endif
    int policy;
    if (pthread_getschedparam(pthread_self(), &policy, &params) == 0) {
        meta->policy = policy;
        meta->priority = params.sched_priority;
    }
    meta->clock_resolution_known = clock_getres(CLOCK_MONOTONIC, &resolution) == 0 &&
        wc_timespec_ns(&resolution, &meta->clock_resolution_ns) == 0;
}

static const char *policy_name(int policy)
{
    switch (policy) {
    case SCHED_OTHER: return "SCHED_OTHER";
    case SCHED_RR: return "SCHED_RR";
    case SCHED_FIFO: return "SCHED_FIFO";
#ifdef SCHED_SPORADIC
    case SCHED_SPORADIC: return "SCHED_SPORADIC";
#endif
#ifdef SCHED_OFFLINING
    case SCHED_OFFLINING: return "SCHED_OFFLINING";
#endif
#ifdef SCHED_HIGH_PRIORITY_IST
    case SCHED_HIGH_PRIORITY_IST: return "SCHED_HIGH_PRIORITY_IST";
#endif
    default: return NULL;
    }
}

/* Format a ratio as a percentage rounded to four decimal places without a locale. */
static void print_percent(FILE *out, uint64_t numerator, uint64_t denominator,
                          const char *unavailable)
{
    if (!denominator) {
        fputs(unavailable, out);
        return;
    }
    uint64_t scaled = (numerator * UINT64_C(1000000) + denominator / 2) / denominator;
    fprintf(out, "%" PRIu64 ".%04" PRIu64, scaled / 10000, scaled % 10000);
}

static void json_string(FILE *out, const char *value)
{
    if (!value || !*value) {
        fputs("null", out);
        return;
    }
    fputc('"', out);
    for (const unsigned char *p = (const unsigned char *)value; *p; ++p) {
        if (*p == '"' || *p == 92) {
            fputc(92, out);
            fputc(*p, out);
        } else if (*p < 32 || *p >= 127) {
            fprintf(out, "\\u%04x", (unsigned)*p);
        } else {
            fputc(*p, out);
        }
    }
    fputc('"', out);
}

static void optional_number(FILE *out, uint64_t number, int known, const char *unavailable)
{
    if (known)
        fprintf(out, "%" PRIu64, number);
    else
        fputs(unavailable, out);
}

static void write_csv(FILE *out, const struct wc_measurement *run)
{
    fputs("release_index,deadline_ns,wake_ns,lateness_ns,skipped_after\n", out);
    for (size_t i = 0; i < run->count; ++i) {
        const struct wc_sample *sample = &run->samples[i];
        uint64_t deadline = wc_deadline(run, sample->release);
        uint64_t late = sample->wake - deadline;
        fprintf(out, "%" PRIu32 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",
                sample->release, deadline, sample->wake, late,
                wc_skipped(late, run->period_ns, run->requested - sample->release));
    }
}

static void write_json(FILE *out, const struct wc_measurement *run,
                       const struct wc_statistics *stats, const struct wc_metadata *meta,
                       int verdict)
{
    fprintf(out, "{\n  \"schema_version\": 1,\n  \"tool\": \"qnx-wakecheck\",\n"
                 "  \"tool_version\": \"%s\",\n  \"platform\": {\n    \"os\": ", WC_VERSION);
    json_string(out, meta->os.sysname);
    fputs(",\n    \"version\": ", out);
    json_string(out, meta->os.release);
    fputs(",\n    \"os_build\": ", out);
    json_string(out, meta->os.version);
    fputs(",\n    \"machine\": ", out);
    json_string(out, meta->os.machine);
    fputs(",\n    \"build_target\": ", out);
    json_string(out, wc_target());
    fputs(",\n    \"backend\": ", out);
    json_string(out, wc_backend());
    fputs(",\n    \"compiler\": ", out);
    json_string(out, __VERSION__);
    fputs(",\n    \"clock\": \"CLOCK_MONOTONIC\",\n    \"clock_resolution_ns\": ", out);
    optional_number(out, meta->clock_resolution_ns, meta->clock_resolution_known, "null");
    fputs(",\n    \"cpu_count\": ", out);
    optional_number(out, (uint64_t)meta->cpus_online, meta->cpus_online > 0, "null");
    fputs(",\n    \"scheduling_policy\": ", out);
    optional_number(out, (uint64_t)meta->policy, meta->policy >= 0, "null");
    fputs(",\n    \"scheduling_policy_name\": ", out);
    json_string(out, policy_name(meta->policy));
    fputs(",\n    \"scheduling_priority\": ", out);
    optional_number(out, (uint64_t)meta->priority, meta->priority >= 0, "null");
    fprintf(out, "\n  },\n  \"configuration\": {\n    \"period_us\": %" PRIu64
                 ",\n    \"budget_us\": %" PRIu64 ",\n    \"scheduled_releases\": %" PRIu32
                 "\n  },\n  \"results\": {\n    \"observed_wakes\": %zu,"
                 "\n    \"skipped_releases\": %" PRIu32 ",\n    \"skipped_before_sleep\": %" PRIu32
                 ",\n    \"longest_skip_sequence\": %" PRIu32 ",\n    \"over_budget\": %zu",
            run->period_ns / 1000, run->budget_ns / 1000, run->requested, run->count,
            stats->skipped, run->skipped_before, stats->longest_skip, stats->over_budget);
    fputs(",\n    \"skip_percentage\": ", out);
    print_percent(out, stats->skipped, run->requested, "null");
    fputs(",\n    \"over_budget_percentage\": ", out);
    print_percent(out, stats->over_budget, run->count, "null");
    static const char *const names[] = {"min", "p50", "p90", "p95", "p99", "max", "mean"};
    const uint64_t latency[] = {stats->minimum, stats->p50, stats->p90, stats->p95,
                                stats->p99, stats->maximum, stats->mean};
    for (size_t i = 0; i < sizeof(names) / sizeof(*names); ++i) {
        fprintf(out, ",\n    \"%s_lateness_ns\": ", names[i]);
        optional_number(out, latency[i], run->count != 0, "null");
    }
    fprintf(out, "\n  },\n  \"verdict\": {\n    \"status\": \"%s\",\n"
                 "    \"exit_code\": %d,\n    \"reasons\": [", verdict ? "FAIL" : "PASS", verdict);
    if (stats->over_budget)
        fputs("\"BUDGET_EXCEEDED\"", out);
    if (stats->skipped)
        fputs(stats->over_budget ? ", \"RELEASES_SKIPPED\"" : "\"RELEASES_SKIPPED\"", out);
    fputs("]\n  }\n}\n", out);
}

static int same_file(const struct stat *a, const struct stat *b)
{
    return a->st_dev == b->st_dev && a->st_ino == b->st_ino;
}

int wc_write_outputs(const char *csv, const char *json, const struct wc_measurement *run,
                     const struct wc_statistics *stats, const struct wc_metadata *meta,
                     int verdict)
{
    const char *paths[] = {csv, json};
    int fd[] = {-1, -1};
    struct stat identity[2], stdout_id;
    int stdout_known = fstat(STDOUT_FILENO, &stdout_id) == 0;
    int result = -1;
    size_t i;
    /* Open and compare actual file identities before any truncation. */
    for (i = 0; i < 2; ++i) {
        if (!paths[i])
            continue;
        fd[i] = open(paths[i], O_WRONLY | O_CREAT | O_NONBLOCK, 0666);
        if (fd[i] == -1 || fstat(fd[i], &identity[i]) == -1)
            goto fail;
        if (!S_ISREG(identity[i].st_mode) && !S_ISCHR(identity[i].st_mode)) {
            errno = EINVAL;
            goto fail;
        }
        if ((i == 1 && fd[0] != -1 && same_file(&identity[0], &identity[1])) ||
            (stdout_known && S_ISREG(identity[i].st_mode) && same_file(&identity[i], &stdout_id))) {
            fprintf(stderr, "output error: CSV, JSON and stdout require distinct destinations\n");
            goto done;
        }
    }
    for (i = 0; i < 2; ++i) {
        if (fd[i] == -1)
            continue;
        if (S_ISREG(identity[i].st_mode) && ftruncate(fd[i], 0) == -1)
            goto fail;
        FILE *out = fdopen(fd[i], "w");
        if (!out)
            goto fail;
        fd[i] = -1;
        if (i == 0)
            write_csv(out, run);
        else
            write_json(out, run, stats, meta, verdict);
        int write_error = ferror(out) ? EIO : 0;
        if (fclose(out) == EOF)
            write_error = errno;
        if (write_error) {
            errno = write_error;
            goto fail;
        }
    }
    result = 0;
    goto done;
fail:
    fprintf(stderr, "output error: cannot write %s: %s\n", paths[i], strerror(errno));
done:
    for (i = 0; i < 2; ++i)
        if (fd[i] != -1)
            close(fd[i]);
    return result;
}

static const char *available(const char *value)
{
    return value && *value ? value : "unavailable";
}

int wc_print_summary(const struct wc_measurement *run, const struct wc_statistics *stats,
                     const struct wc_metadata *meta, int verdict)
{
    printf("QNX Wakecheck %s\nbackend=%s\n", WC_VERSION, wc_backend());
    printf("build_compiler=%s\n", __VERSION__);
    printf("os=%s release=%s version=%s machine=%s\n", available(meta->os.sysname),
           available(meta->os.release), available(meta->os.version), available(meta->os.machine));
    fputs("cpus_online=", stdout);
    optional_number(stdout, (uint64_t)meta->cpus_online, meta->cpus_online > 0, "unavailable");
    fputs(" scheduling_policy=", stdout);
    optional_number(stdout, (uint64_t)meta->policy, meta->policy >= 0, "unavailable");
    fputs(" scheduling_priority=", stdout);
    optional_number(stdout, (uint64_t)meta->priority, meta->priority >= 0, "unavailable");
    printf("\nscheduling_policy_name=%s build_target=%s clock=CLOCK_MONOTONIC\n",
           available(policy_name(meta->policy)), wc_target());
    fputs("clock_resolution_ns=", stdout);
    optional_number(stdout, meta->clock_resolution_ns, meta->clock_resolution_known, "unavailable");
    printf("\nperiod_ms=%" PRIu64 " budget_us=%" PRIu64 " scheduled_releases=%" PRIu32 "\n",
           run->period_ns / 1000000, run->budget_ns / 1000, run->requested);
    printf("sample_count=%zu skipped_releases=%" PRIu32 " skipped_before_sleep=%" PRIu32 "\n",
           run->count, stats->skipped, run->skipped_before);
    if (run->count) {
        printf("p99_lateness_ns=%" PRIu64 " max_lateness_ns=%" PRIu64 "\n",
               stats->p99, stats->maximum);
        printf("min_lateness_ns=%" PRIu64 " p50_lateness_ns=%" PRIu64
               " p90_lateness_ns=%" PRIu64 " p95_lateness_ns=%" PRIu64
               " mean_lateness_ns=%" PRIu64 "\n",
               stats->minimum, stats->p50, stats->p90, stats->p95, stats->mean);
    } else {
        puts("p99_lateness_ns=unavailable max_lateness_ns=unavailable");
        puts("min_lateness_ns=unavailable p50_lateness_ns=unavailable p90_lateness_ns=unavailable"
             " p95_lateness_ns=unavailable mean_lateness_ns=unavailable");
    }
    printf("longest_skip_sequence=%" PRIu32 " skip_percentage=", stats->longest_skip);
    print_percent(stdout, stats->skipped, run->requested, "unavailable");
    fputs(" over_budget_percentage=", stdout);
    print_percent(stdout, stats->over_budget, run->count, "unavailable");
    printf("\nover_budget=%zu result=%s\n", stats->over_budget, verdict ? "FAIL" : "PASS");
    return fflush(stdout) == EOF || ferror(stdout) ? -1 : 0;
}
