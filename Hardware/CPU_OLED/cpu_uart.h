#ifndef CPU_UART_H
#define CPU_UART_H

#include "stm32f1xx_hal.h"
#include "cpu_protocol.h"

void CpuUart_Start(UART_HandleTypeDef *uart);
void CpuUart_OnReceive(UART_HandleTypeDef *uart);
void CpuUart_OnError(UART_HandleTypeDef *uart);
bool CpuUart_Take(CpuSample *sample, uint32_t *received_ms, uint32_t *observed_ms);

#endif
