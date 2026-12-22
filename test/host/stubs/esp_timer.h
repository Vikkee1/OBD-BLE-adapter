#pragma once
#include <stdint.h>

/* Host-test stand-in for ESP-IDF's esp_timer.h. obd_diag's clock is
 * always routed through the obd_diag_set_hooks() seam in tests, so this
 * is never actually called - it only needs to exist so real_now_ms()
 * (obd_diag.c's default hook, unused once a test installs its own) links. */
static inline int64_t esp_timer_get_time(void) { return 0; }
