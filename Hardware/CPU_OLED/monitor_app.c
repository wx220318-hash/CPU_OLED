#include "monitor_app.h"

#include <string.h>

#include "cpu_uart.h"
#include "monitor_screen.h"
#include "ssd1306.h"

enum { OLED_RETRY_MS = 250 };
typedef enum { PAGE_PC, PAGE_ROOM } MonitorPage;

static TelemetryMonitor monitors[TELEMETRY_DEVICE_COUNT];
static I2C_HandleTypeDef *display_bus;
static RotaryEncoder *page_encoder;
static Dht11 *room_sensor;
static Ssd1306 display;
static OledFrame frame;
static MonitorPage selected_page;
static MonitorPage displayed_page;
static TelemetryReading displayed[TELEMETRY_DEVICE_COUNT];
static Dht11Reading displayed_room;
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

void MonitorApp_Start(UART_HandleTypeDef *uart, I2C_HandleTypeDef *i2c,
                      RotaryEncoder *encoder, Dht11 *sensor)
{
    const uint32_t now = HAL_GetTick();
    for (unsigned device = 0; device < TELEMETRY_DEVICE_COUNT; ++device) {
        TelemetryMonitor_Start(&monitors[device], now);
    }
    CpuUart_Start(uart);
    display_bus = i2c;
    page_encoder = encoder;
    room_sensor = sensor;
    selected_page = PAGE_PC;
    display_ready = false;
    last_display_attempt = now - OLED_RETRY_MS;
}

void MonitorApp_Poll(void)
{
    const CpuUartSnapshot incoming = CpuUart_Take();
    const uint32_t now = incoming.observed_ms;
    if (RotaryEncoder_TakePageChange(page_encoder)) {
        selected_page = selected_page == PAGE_PC ? PAGE_ROOM : PAGE_PC;
    }

    const bool page_changed = selected_page != displayed_page;
    bool changed = !display_ready || page_changed;
    bool hide_previous = page_changed;
    TelemetryReading current[TELEMETRY_DEVICE_COUNT];
    for (unsigned device = 0; device < TELEMETRY_DEVICE_COUNT; ++device) {
        const CpuUartReading received = incoming.readings[device];
        if (received.pending) {
            TelemetryMonitor_Accept(&monitors[device], received.sample, received.received_ms);
        }
        current[device] = TelemetryMonitor_Read(&monitors[device], now);
        if (selected_page == PAGE_PC) {
            changed = changed || !same_reading(current[device], displayed[device]);
            hide_previous = hide_previous || (displayed[device].state == TELEMETRY_LIVE &&
                                              current[device].state != TELEMETRY_LIVE);
        }
    }
    if (!Dht11_Poll(room_sensor, now)) {
        return;
    }

    const Dht11Reading room = Dht11_Read(room_sensor);
    if (selected_page == PAGE_ROOM) {
        changed = changed || !same_room_reading(room, displayed_room);
        hide_previous = hide_previous || (displayed_room.state == DHT11_LIVE &&
                                          room.state != DHT11_LIVE);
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

    if (selected_page == PAGE_PC) {
        MonitorScreen_Render(&frame, current);
    } else {
        MonitorScreen_RenderRoom(&frame, room);
    }
    display_ready = Ssd1306_Write(&display, &frame, display_ready && hide_previous);
    if (!display_ready) {
        last_display_attempt = HAL_GetTick();
        return;
    }

    displayed_page = selected_page;
    if (selected_page == PAGE_PC) {
        memcpy(displayed, current, sizeof(displayed));
    } else {
        displayed_room = room;
    }
}
