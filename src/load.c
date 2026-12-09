#include "platform.h"
#include "timing.h"

#include <inttypes.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdint.h>

int main(int argc, char **argv)
{
    uint64_t seconds, now, end;
    volatile uint64_t state = 1;
    unsigned i;
    int policy;
    struct sched_param scheduling;
    if (argc != 2 || wc_parse_uint(argv[1], 3600, &seconds) != 0 || seconds == 0) {
        fprintf(stderr, "Usage: wakecheck-load SECONDS (1..3600); one CPU worker\n");
        return 2;
    }
    if (pthread_getschedparam(pthread_self(), &policy, &scheduling) != 0 ||
        wc_now(&now) || wc_add(now, seconds * WC_NS_PER_SEC, &end))
        return 2;
    printf("worker_started seconds=%" PRIu64 " scheduling_policy=%d scheduling_priority=%d\n",
           seconds, policy, scheduling.sched_priority);
    if (fflush(stdout) != 0)
        return 2;
    do {
        for (i = 0; i < 4096; ++i)
            state = state * UINT64_C(6364136223846793005) + 1;
        if (wc_now(&now))
            return 2;
    } while (now < end);
    printf("worker_complete seconds=%" PRIu64 " checksum=%" PRIu64 "\n", seconds, state);
    return fflush(stdout) == 0 ? 0 : 2;
}
