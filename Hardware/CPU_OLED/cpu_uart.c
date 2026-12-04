#include "cpu_uart.h"

static UART_HandleTypeDef *input_uart;
static CpuFrameParser parser;
static uint8_t input_byte;

// The interrupt owns these fields until the foreground takes a snapshot.
static volatile CpuSample latest_sample;
static volatile uint32_t latest_tick;
static volatile bool sample_pending;

void CpuUart_Start(UART_HandleTypeDef *uart)
{
    input_uart = uart;
    sample_pending = false;
    CpuFrame_Reset(&parser);
    (void)HAL_UART_Receive_IT(uart, &input_byte, 1);
}

void CpuUart_OnReceive(UART_HandleTypeDef *uart)
{
    if (uart != input_uart || uart->ErrorCode != HAL_UART_ERROR_NONE) {
        return;
    }

    CpuSample sample;
    if (CpuFrame_Push(&parser, input_byte, &sample)) {
        latest_sample = sample;
        latest_tick = HAL_GetTick();
        sample_pending = true;
    }
    (void)HAL_UART_Receive_IT(uart, &input_byte, 1);
}

void CpuUart_OnError(UART_HandleTypeDef *uart)
{
    if (uart != input_uart) {
        return;
    }

    CpuFrame_Reset(&parser);
    if (uart->RxState == HAL_UART_STATE_READY) {
        (void)HAL_UART_Receive_IT(uart, &input_byte, 1);
    }
}

bool CpuUart_Take(CpuSample *sample, uint32_t *received_ms, uint32_t *observed_ms)
{
    const uint32_t previous_interrupt_mask = __get_PRIMASK();
    __disable_irq();
    *observed_ms = HAL_GetTick();
    const bool pending = sample_pending;
    if (pending) {
        *sample = latest_sample;
        *received_ms = latest_tick;
        sample_pending = false;
    }
    __set_PRIMASK(previous_interrupt_mask);
    return pending;
}
