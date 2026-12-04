#include "monitor_app.h"

#include <string.h>

#include "cpu_uart.h"
#include "monitor_screen.h"
#include "ssd1306.h"

enum { OLED_RETRY_MS = 250 };

static TelemetryMonitor monitors[TELEMETRY_DEVICE_COUNT];
static I2C_HandleTypeDef *display_bus;
static Ssd1306 display;
static OledFrame frame;
static TelemetryReading displayed[TELEMETRY_DEVICE_COUNT];
static bool display_ready;
static uint32_t last_display_attempt;

static bool same_reading(TelemetryReading left, TelemetryReading right)
{
    return left.state == right.state &&
           left.sample.usage_percent == right.sample.usage_percent &&
           left.sample.temperature_celsius == right.sample.temperature_celsius;
}

void MonitorApp_Start(UART_HandleTypeDef *uart, I2C_HandleTypeDef *i2c)
{
    const uint32_t now = HAL_GetTick();
    for (unsigned device = 0; device < TELEMETRY_DEVICE_COUNT; ++device) {
        TelemetryMonitor_Start(&monitors[device], now);
    }
    CpuUart_Start(uart);
    display_bus = i2c;
    display_ready = false;
    last_display_attempt = now - OLED_RETRY_MS;
}

void MonitorApp_Poll(void)
{
    const CpuUartSnapshot incoming = CpuUart_Take();
    const uint32_t now = incoming.observed_ms;
    TelemetryReading current[TELEMETRY_DEVICE_COUNT];
    bool changed = !display_ready;
    bool hide_previous = false;
    for (unsigned device = 0; device < TELEMETRY_DEVICE_COUNT; ++device) {
        const CpuUartReading received = incoming.readings[device];
        if (received.pending) {
            TelemetryMonitor_Accept(&monitors[device], received.sample, received.received_ms);
        }
        current[device] = TelemetryMonitor_Read(&monitors[device], now);
        changed = changed || !same_reading(current[device], displayed[device]);
        hide_previous = hide_previous || (displayed[device].state == TELEMETRY_LIVE &&
                                          current[device].state != TELEMETRY_LIVE);
    }

    if (!changed) {
        return;
    }

    if (!display_ready) {
        if ((now - last_display_attempt) < OLED_RETRY_MS) {
            return;
        }
        last_display_attempt = now;
        if (!Ssd1306_Connect(&display, display_bus)) {
            return;
        }
    }

    MonitorScreen_Render(&frame, current);
    display_ready = Ssd1306_Write(&display, &frame, display_ready && hide_previous);
    if (display_ready) {
        memcpy(displayed, current, sizeof(displayed));
    } else {
        last_display_attempt = HAL_GetTick();
    }
}
