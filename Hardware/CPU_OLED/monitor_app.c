#include "monitor_app.h"

#include "cpu_uart.h"
#include "monitor_screen.h"
#include "ssd1306.h"

enum { OLED_RETRY_MS = 250 };

static CpuMonitor monitor;
static I2C_HandleTypeDef *display_bus;
static Ssd1306 display;
static OledFrame frame;
static CpuReading displayed;
static bool display_ready;
static uint32_t last_display_attempt;

static bool same_reading(CpuReading left, CpuReading right)
{
    return left.state == right.state &&
           left.sample.usage_percent == right.sample.usage_percent &&
           left.sample.temperature_celsius == right.sample.temperature_celsius;
}

void MonitorApp_Start(UART_HandleTypeDef *uart, I2C_HandleTypeDef *i2c)
{
    const uint32_t now = HAL_GetTick();
    CpuMonitor_Start(&monitor, now);
    CpuUart_Start(uart);
    display_bus = i2c;
    last_display_attempt = now - OLED_RETRY_MS;
}

void MonitorApp_Poll(void)
{
    CpuSample sample;
    uint32_t received_ms;
    uint32_t now;
    if (CpuUart_Take(&sample, &received_ms, &now)) {
        CpuMonitor_Accept(&monitor, sample, received_ms);
    }

    const CpuReading current = CpuMonitor_Read(&monitor, now);
    if (display_ready && same_reading(current, displayed)) {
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

    const bool hide_previous = display_ready && displayed.state == CPU_LIVE &&
                               current.state == CPU_NO_DATA;
    MonitorScreen_Render(&frame, current);
    display_ready = Ssd1306_Write(&display, &frame, hide_previous);
    if (display_ready) {
        displayed = current;
    } else {
        last_display_attempt = HAL_GetTick();
    }
}
