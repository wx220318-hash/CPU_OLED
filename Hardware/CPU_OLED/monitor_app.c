#include "monitor_app.h"

#include "cpu_uart.h"
#include "monitor_screen.h"
#include "tft_lcd.h"

enum { TFT_RETRY_MS = 1500 };

static TelemetryMonitor monitors[TELEMETRY_DEVICE_COUNT];
static TelemetryReading displayed[TELEMETRY_DEVICE_COUNT];
static Dht11 *room_sensor;
static Dht11Reading displayed_room;
static CpuHistory history;
static bool history_dirty;
static bool display_ready;
static uint32_t last_display_attempt;

static bool same_reading(TelemetryReading left, TelemetryReading right)
{
    return left.state == right.state &&
           left.sample.usage_percent == right.sample.usage_percent &&
           left.sample.temperature_celsius == right.sample.temperature_celsius;
}

static bool same_room_reading(Dht11Reading left, Dht11Reading right)
{
    return left.state == right.state &&
           left.temperature_tenths == right.temperature_tenths &&
           left.humidity_tenths == right.humidity_tenths;
}

void MonitorApp_Start(UART_HandleTypeDef *uart, Dht11 *sensor)
{
    const uint32_t now = HAL_GetTick();
    for (unsigned device = 0; device < TELEMETRY_DEVICE_COUNT; ++device) {
        TelemetryMonitor_Start(&monitors[device], now);
    }
    CpuUart_Start(uart);
    room_sensor = sensor;
    history_dirty = false;
    display_ready = false;
    last_display_attempt = now - TFT_RETRY_MS;
}

void MonitorApp_Poll(void)
{
    const CpuUartSnapshot incoming = CpuUart_Take(&history);
    const uint32_t now = incoming.observed_ms;
    history_dirty = history_dirty || incoming.history_changed;

    TelemetryReading current[TELEMETRY_DEVICE_COUNT];
    for (unsigned device = 0; device < TELEMETRY_DEVICE_COUNT; ++device) {
        const CpuUartReading received = incoming.readings[device];
        if (received.pending) {
            TelemetryMonitor_Accept(&monitors[device], received.sample, received.received_ms);
        }
        current[device] = TelemetryMonitor_Read(&monitors[device], now);
    }
    if (!Dht11_Poll(room_sensor, now)) {
        return;
    }

    const bool redraw_all = !display_ready;
    if (redraw_all) {
        if ((now - last_display_attempt) < TFT_RETRY_MS) {
            return;
        }
        last_display_attempt = now;
        if (TftLcd_Initialize() == TFT_LCD_NONE) {
            return;
        }
        MonitorScreen_DrawBase();
    }

    for (unsigned device = 0; device < TELEMETRY_DEVICE_COUNT; ++device) {
        if (redraw_all || !same_reading(current[device], displayed[device])) {
            MonitorScreen_DrawDevice((TelemetryDevice)device, current[device]);
            displayed[device] = current[device];
        }
    }

    const Dht11Reading room = Dht11_Read(room_sensor);
    if (redraw_all || !same_room_reading(room, displayed_room)) {
        MonitorScreen_DrawRoom(room);
        displayed_room = room;
    }

    if (redraw_all || history_dirty) {
        MonitorScreen_DrawHistory(&history);
        history_dirty = false;
    }

    if (redraw_all) {
        TftLcd_EnableBacklight();
        display_ready = true;
    }
}
