#ifndef WAKECHECK_PLATFORM_H
#define WAKECHECK_PLATFORM_H

#include <stdint.h>

/* Return zero on success, otherwise an errno value. */
int wc_now(uint64_t *ns);
int wc_sleep_until(uint64_t deadline);
const char *wc_backend(void);
const char *wc_target(void);

#endif
