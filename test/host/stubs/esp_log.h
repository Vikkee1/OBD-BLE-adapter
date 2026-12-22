#pragma once
/* Host-test stand-in for ESP-IDF's esp_log.h - logging is a no-op so
 * test output stays readable. */

#define ESP_LOGE(tag, fmt, ...)       ((void)0)
#define ESP_LOGW(tag, fmt, ...)       ((void)0)
#define ESP_LOGI(tag, fmt, ...)       ((void)0)
#define ESP_LOGD(tag, fmt, ...)       ((void)0)
#define ESP_LOGV(tag, fmt, ...)       ((void)0)
#define ESP_EARLY_LOGW(tag, fmt, ...) ((void)0)
