#pragma once
/* Host-test stand-in for ESP-IDF's esp_twai.h - obd_diag.c never touches
 * the TWAI driver directly (it goes through the can_send() seam), this
 * only needs to exist so can_tasks.h parses. */

typedef struct twai_node_t *twai_node_handle_t;
