#include "cpu_uart.h"

static UART_HandleTypeDef *input_uart;
static TelemetryParser parser;
static uint8_t input_byte;

// Each device has its own latest sample even when the two frames arrive together.
static volatile CpuUartReading latest[TELEMETRY_DEVICE_COUNT];

void CpuUart_Start(UART_HandleTypeDef *uart)
{
    input_uart = uart;
    for (unsigned device = 0; device < TELEMETRY_DEVICE_COUNT; ++device) {
        latest[device].pending = false;
    }
    TelemetryParser_Reset(&parser);
    (void)HAL_UART_Receive_IT(uart, &input_byte, 1);
}

void CpuUart_OnReceive(UART_HandleTypeDef *uart)
{
    if (uart != input_uart || uart->ErrorCode != HAL_UART_ERROR_NONE) {
        return;
    }

    TelemetryFrame frame;
    if (TelemetryParser_Push(&parser, input_byte, &frame)) {
        latest[frame.device].sample = frame.sample;
        latest[frame.device].received_ms = HAL_GetTick();
        latest[frame.device].pending = true;
    }
    (void)HAL_UART_Receive_IT(uart, &input_byte, 1);
}

void CpuUart_OnError(UART_HandleTypeDef *uart)
{
    if (uart != input_uart) {
        return;
    }

    TelemetryParser_Reset(&parser);
    if (uart->RxState == HAL_UART_STATE_READY) {
        (void)HAL_UART_Receive_IT(uart, &input_byte, 1);
    }
}

CpuUartSnapshot CpuUart_Take(void)
{
    CpuUartSnapshot snapshot = {0};
    const uint32_t previous_interrupt_mask = __get_PRIMASK();
    __disable_irq();
    snapshot.observed_ms = HAL_GetTick();
    for (unsigned device = 0; device < TELEMETRY_DEVICE_COUNT; ++device) {
        if (latest[device].pending) {
            snapshot.readings[device] = latest[device];
            latest[device].pending = false;
        }
    }
    __set_PRIMASK(previous_interrupt_mask);
    return snapshot;
}
