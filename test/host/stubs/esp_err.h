#pragma once
/* Host-test stand-in for ESP-IDF's esp_err.h - just enough for obd_diag.c
 * and the headers it pulls in to parse on a plain gcc host build. */

typedef int esp_err_t;

#define ESP_OK                0
#define ESP_FAIL              -1
#define ESP_ERR_INVALID_STATE 0x103
#define ESP_ERR_NO_MEM        0x101

#define ESP_ERROR_CHECK(x) do { (void)(x); } while (0)
