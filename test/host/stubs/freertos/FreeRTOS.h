#pragma once
/* Host-test stand-in for FreeRTOS.h - just the handful of types/macros
 * the project's own headers reference at header scope. */

typedef long          BaseType_t;
typedef unsigned long UBaseType_t;
typedef unsigned long TickType_t;

#define pdTRUE  1
#define pdFALSE 0

#define pdMS_TO_TICKS(ms) (ms)
#define portMAX_DELAY     0xFFFFFFFFUL
#define configASSERT(x)   ((void)0)
