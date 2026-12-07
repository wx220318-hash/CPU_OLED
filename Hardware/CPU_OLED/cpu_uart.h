#ifndef CPU_UART_H
#define CPU_UART_H

#include "stm32f1xx_hal.h"
#include "cpu_history.h"
#include "cpu_protocol.h"

typedef struct {
    TelemetrySample sample;
    uint32_t received_ms;
    bool pending;
} CpuUartReading;

typedef struct {
    CpuUartReading readings[TELEMETRY_DEVICE_COUNT];
    uint32_t observed_ms;
    bool history_changed;
} CpuUartSnapshot;

void CpuUart_Start(UART_HandleTypeDef *uart);
void CpuUart_OnReceive(UART_HandleTypeDef *uart);
void CpuUart_OnError(UART_HandleTypeDef *uart);
CpuUartSnapshot CpuUart_Take(CpuHistory *history_snapshot);

#endif
