/* Simulated test fixtures, never used by the release executable. */
#include "platform.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

static uint64_t current = UINT64_C(1000000000);
static unsigned reads, sleeps;

static int mode(const char *name)
{
    const char *value = getenv("WAKECHECK_FIXTURE");
    return value && strcmp(value, name) == 0;
}

int wc_now(uint64_t *ns)
{
    if (mode("clock-error"))
        return EIO;
    if (++reads == 2) {
        if (mode("before")) current += 35000000;
        if (mode("all-skipped")) current += 1000000000;
    }
    *ns = current;
    return 0;
}

int wc_sleep_until(uint64_t deadline)
{
    if (mode("sleep-error"))
        return EIO;
    current = deadline;
    if (mode("equal")) current += 1000000;
    if (mode("over")) current += 1000001;
    if (mode("early")) --current;
    if (mode("skip") && sleeps == 0) current += 25000000;
    if (mode("exact-skip") && sleeps == 0) current += 20000000;
    if (mode("percentile")) current += (uint64_t)(100 - sleeps) * 1000;
    ++sleeps;
    return 0;
}

const char *wc_backend(void)
{
    return "SIMULATED TEST FIXTURE: not a runtime measurement";
}
