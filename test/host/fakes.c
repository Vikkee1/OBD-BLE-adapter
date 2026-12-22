/* Link-time stand-ins for the real ESP-IDF-backed functions obd_diag.c
 * references by name (can_tasks.c / message_bus.c are not part of this
 * build). Every test installs its own hooks via obd_diag_set_hooks()
 * before exercising a code path that would reach these, and
 * obd_request_task() itself is never called by a test - so if one of
 * these actually fires, a test is missing a stub. Fail loudly instead
 * of silently doing nothing. */

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "esp_err.h"
#include "can_types.h"
#include "message_bus.h"

static void unexpected_call(const char *fn)
{
    fprintf(stderr, "FATAL: %s() invoked in host test with no hook override\n", fn);
    abort();
}

esp_err_t can_send(uint32_t id, const uint8_t payload[8], const uint8_t len)
{
    (void)id; (void)payload; (void)len;
    unexpected_call("can_send");
    return ESP_FAIL;
}

bool ble_mailbox_post(const app_msg_t *msg)
{
    (void)msg;
    unexpected_call("ble_mailbox_post");
    return false;
}

bool obd_mailbox_receive(app_msg_t *msg, uint32_t timeout_ms)
{
    (void)msg; (void)timeout_ms;
    unexpected_call("obd_mailbox_receive");
    return false;
}
