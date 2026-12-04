#include "cpu_uart.h"
#include "monitor_app.h"
#include "monitor_screen.h"

#include <stdio.h>
#include <string.h>

#define EXPECT(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)

static UART_HandleTypeDef uart = {.RxState = HAL_UART_STATE_READY};
static I2C_HandleTypeDef bus;
static OledFrame display_ram;
static bool screen_on;
static uint32_t tick;
static uint8_t *receive_buffer;
static uint32_t interrupt_mask;
static const char *pending_uart_frame;
static unsigned display_page;

static void receive_frame(const char *bytes)
{
    for (; *bytes != '\0'; ++bytes) {
        *receive_buffer = (uint8_t)*bytes;
        uart.RxState = HAL_UART_STATE_READY;
        CpuUart_OnReceive(&uart);
    }
}

HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *port, uint8_t *data, uint16_t count)
{
    if (count != 1 || port->RxState != HAL_UART_STATE_READY) {
        return HAL_ERROR;
    }
    port->RxState = HAL_UART_STATE_BUSY_RX;
    receive_buffer = data;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *i2c, uint16_t address,
                                       uint32_t trials, uint32_t timeout)
{
    (void)i2c;
    (void)trials;
    (void)timeout;
    return address == (0x3Du << 1) ? HAL_OK : HAL_ERROR;
}

HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *i2c, uint16_t address, uint8_t *bytes,
                                          uint16_t length, uint32_t timeout)
{
    (void)i2c;
    (void)timeout;
    if (address != (0x3Du << 1) || length < 2) {
        return HAL_ERROR;
    }
    if (bytes[0] == 0x40 && length == OLED_WIDTH + 1 && display_page < OLED_PAGE_COUNT) {
        memcpy(display_ram.pages[display_page++], bytes + 1, OLED_WIDTH);
        return HAL_OK;
    }
    if (bytes[0] != 0x00) {
        return HAL_ERROR;
    }
    switch (bytes[1]) {
    case 0xAE: screen_on = false; break;
    case 0xAF: screen_on = true; break;
    case 0x21: display_page = 0; break;
    default: return HAL_ERROR;
    }
    return HAL_OK;
}

uint32_t HAL_GetTick(void)
{
    return tick;
}

uint32_t __get_PRIMASK(void)
{
    return interrupt_mask;
}

void __disable_irq(void)
{
    interrupt_mask = 1;
}

void __set_PRIMASK(uint32_t saved)
{
    interrupt_mask = saved;
    if (saved == 0 && pending_uart_frame != NULL) {
        const char *bytes = pending_uart_frame;
        pending_uart_frame = NULL;
        receive_frame(bytes);
        ++tick;
    }
}

static bool shows(TelemetryReading cpu, TelemetryReading gpu)
{
    const TelemetryReading readings[TELEMETRY_DEVICE_COUNT] = {cpu, gpu};
    OledFrame expected;
    MonitorScreen_Render(&expected, readings);
    return screen_on && memcmp(&display_ram, &expected, sizeof(expected)) == 0;
}

int main(void)
{
    const TelemetryReading wait = {.state = TELEMETRY_WAIT};
    const TelemetryReading first_cpu = {.state = TELEMETRY_LIVE, .sample = {37, 56}};
    const TelemetryReading newer_cpu = {.state = TELEMETRY_LIVE, .sample = {42, 61}};
    const TelemetryReading first_gpu = {.state = TELEMETRY_LIVE, .sample = {72, 64}};
    const TelemetryReading newer_gpu = {.state = TELEMETRY_LIVE, .sample = {99, 85}};
    const TelemetryReading expired = {.state = TELEMETRY_NO_DATA};

    MonitorApp_Start(&uart, &bus);
    MonitorApp_Poll();
    EXPECT(shows(wait, wait));

    receive_frame("@CPU,037,056*B1\n");
    MonitorApp_Poll();
    EXPECT(shows(first_cpu, wait));

    // The interrupt publishes a sample at 2999 just after the foreground
    // takes the snapshot. The clock then reaches the old deadline.
    tick = 2999;
    pending_uart_frame = "@CPU,042,061*A9\n";
    MonitorApp_Poll();
    EXPECT(shows(first_cpu, wait));
    MonitorApp_Poll();
    EXPECT(shows(newer_cpu, expired));

    tick = 5998;
    receive_frame("@CPU,037,056*00\n");
    MonitorApp_Poll();
    EXPECT(shows(newer_cpu, expired));

    tick = 5999;
    MonitorApp_Poll();
    EXPECT(shows(expired, expired));

    receive_frame("@CPU,037,056*B1\n");
    MonitorApp_Poll();
    EXPECT(shows(first_cpu, expired));
    const OledFrame cpu_only = display_ram;

    tick = 6100;
    receive_frame("@CPU,037,056*B1\n@GPU,072,064*B5\n");
    MonitorApp_Poll();
    EXPECT(memcmp(&display_ram, &cpu_only, sizeof(cpu_only)) != 0);
    EXPECT(shows(first_cpu, first_gpu));

    tick = 9099;
    receive_frame("@CPU,037,056*B1\n@GPU,072,064*00\n");
    MonitorApp_Poll();
    EXPECT(shows(first_cpu, first_gpu));
    tick = 9100;
    MonitorApp_Poll();
    EXPECT(memcmp(&display_ram, &cpu_only, sizeof(cpu_only)) == 0);

    tick = 9500;
    receive_frame("@GPU,099,085*62\n");
    MonitorApp_Poll();
    EXPECT(shows(first_cpu, newer_gpu));
    tick = 12099;
    MonitorApp_Poll();
    EXPECT(shows(expired, newer_gpu));
    tick = 12500;
    MonitorApp_Poll();
    EXPECT(shows(expired, expired));

    puts("Board logic with simulated UART and OLED: passed");
    return 0;
}
