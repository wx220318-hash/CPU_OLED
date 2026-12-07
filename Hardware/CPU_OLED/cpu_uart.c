#include "cpu_uart.h"

static UART_HandleTypeDef *input_uart;
static TelemetryParser parser;
static uint8_t input_byte;

// Each device has its own latest sample even when the two frames arrive together.
static volatile CpuUartReading latest[TELEMETRY_DEVICE_COUNT];

// The foreground accesses the UART history only with interrupts masked.
static CpuHistory history;
static bool history_changed;

void CpuUart_Start(UART_HandleTypeDef *uart)
{
    input_uart = uart;
    for (unsigned device = 0; device < TELEMETRY_DEVICE_COUNT; ++device) {
        latest[device].pending = false;
    }
    TelemetryParser_Reset(&parser);
    CpuHistory_Start(&history, HAL_GetTick());
    history_changed = true;
    (void)HAL_UART_Receive_IT(uart, &input_byte, 1);
}

void CpuUart_OnReceive(UART_HandleTypeDef *uart)
{
    if (uart != input_uart || uart->ErrorCode != HAL_UART_ERROR_NONE) {
        return;
    }

    TelemetryFrame frame;
    if (TelemetryParser_Push(&parser, input_byte, &frame)) {
        const uint32_t received_ms = HAL_GetTick();
        latest[frame.device].sample = frame.sample;
        latest[frame.device].received_ms = received_ms;
        latest[frame.device].pending = true;
        if (frame.device == TELEMETRY_CPU && CpuHistory_Record(&history, frame.sample.usage_percent, received_ms)) {
            history_changed = true;
        }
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

CpuUartSnapshot CpuUart_Take(CpuHistory *history_snapshot)
{
    CpuUartSnapshot snapshot = {0};
    const uint32_t previous_interrupt_mask = __get_PRIMASK();
    __disable_irq();
    snapshot.observed_ms = HAL_GetTick();
    snapshot.history_changed = CpuHistory_Advance(&history, snapshot.observed_ms) || history_changed;
    if (snapshot.history_changed) {
        *history_snapshot = history;
        history_changed = false;
    }
    for (unsigned device = 0; device < TELEMETRY_DEVICE_COUNT; ++device) {
        if (latest[device].pending) {
            snapshot.readings[device] = latest[device];
            latest[device].pending = false;
        }
    }
    __set_PRIMASK(previous_interrupt_mask);
    return snapshot;
}
