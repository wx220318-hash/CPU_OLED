#include "cpu_uart.h"
#include "monitor_app.h"
#include "monitor_screen.h"
#include "tft_lcd.h"

#include <stdio.h>

#define EXPECT(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)

enum { ROOM_TEST_DATA = 0x400 };
static UART_HandleTypeDef uart = {.RxState = HAL_UART_STATE_READY};
static GPIO_TypeDef sensor_port = {.IDR = ROOM_TEST_DATA};
static Dht11 sensor;
static struct TestCoreDebug core_debug;
static struct TestDwt dwt;
static struct TestExti exti;
struct TestCoreDebug *const CoreDebug = &core_debug;
struct TestDwt *const DWT = &dwt;
struct TestExti *const EXTI = &exti;

static uint32_t tick, interrupt_mask;
static uint8_t *receive_buffer;
static const char *pending_uart_frame;
static bool panel_connected = true;
static bool backlight;
static unsigned init_attempts, base_draws;
static unsigned device_draws[TELEMETRY_DEVICE_COUNT];
static TelemetryReading shown[TELEMETRY_DEVICE_COUNT];
static Dht11Reading shown_room;
static uint8_t shown_history[CPU_HISTORY_SECONDS];

void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *init)
{
    port->mode = init->Mode;
    if (init->Mode == GPIO_MODE_IT_FALLING) {
        EXTI->IMR |= init->Pin;
    }
}

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state)
{
    if (state == GPIO_PIN_SET) {
        port->output |= pin;
    } else {
        port->output &= (uint16_t)~pin;
    }
}

uint32_t HAL_RCC_GetHCLKFreq(void)
{
    return 72000000;
}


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

TftLcdController TftLcd_Initialize(void)
{
    ++init_attempts;
    backlight = false;
    return panel_connected ? TFT_LCD_ILI9341 : TFT_LCD_NONE;
}

void TftLcd_EnableBacklight(void)
{
    backlight = base_draws > 0;
}

void MonitorScreen_DrawBase(void)
{
    ++base_draws;
}

void MonitorScreen_DrawDevice(TelemetryDevice device, TelemetryReading reading)
{
    ++device_draws[device];
    shown[device] = reading;
}

void MonitorScreen_DrawRoom(Dht11Reading reading)
{
    shown_room = reading;
}

void MonitorScreen_DrawHistory(const CpuHistory *history)
{
    for (unsigned index = 0; index < CPU_HISTORY_SECONDS; ++index) {
        shown_history[index] = CpuHistory_At(history, index);
    }
}

static bool shows(TelemetryDevice device, TelemetryState state, uint8_t usage, uint8_t temp)
{
    const TelemetryReading reading = shown[device];
    return reading.state == state && reading.sample.usage_percent == usage &&
           reading.sample.temperature_celsius == temp;
}

static bool room_shows(Dht11Reading reading)
{
    return shown_room.state == reading.state && shown_room.temperature_tenths == reading.temperature_tenths &&
           shown_room.humidity_tenths == reading.humidity_tenths;
}

static void start_app(void)
{
    uart.RxState = HAL_UART_STATE_READY;
    sensor_port.mode = GPIO_MODE_IT_FALLING;
    sensor_port.output = ROOM_TEST_DATA;
    backlight = false;
    base_draws = 0;
    init_attempts = 0;
    Dht11_Start(&sensor, &sensor_port, ROOM_TEST_DATA);
    MonitorApp_Start(&uart, &sensor);
}

static void advance_to(uint32_t target)
{
    while (tick + 1u < target) {
        ++tick;
        MonitorApp_Poll();
    }
    tick = target;
}

static void falling_edge_after(unsigned microseconds)
{
    DWT->CYCCNT += 72u * microseconds;
    Dht11_OnFallingEdge(&sensor);
}

static void send_room_pulses(const uint8_t bytes[5], unsigned zero_us, unsigned one_us)
{
    falling_edge_after(16);
    falling_edge_after(170);
    for (unsigned byte = 0; byte < 5; ++byte) {
        for (unsigned bit = 0; bit < 8; ++bit) {
            falling_edge_after((bytes[byte] & (0x80u >> bit)) ? one_us : zero_us);
        }
    }
}

static void receive_room_frame(uint32_t release_ms, const uint8_t bytes[5])
{
    advance_to(release_ms);
    MonitorApp_Poll();
    send_room_pulses(bytes, 78, 125);
    ++tick;
    MonitorApp_Poll();
}

int main(void)
{
    const unsigned newest = CPU_HISTORY_SECONDS - 1u;
    start_app();
    MonitorApp_Poll();
    EXPECT(backlight && base_draws == 1);
    EXPECT(shows(TELEMETRY_CPU, TELEMETRY_WAIT, 0, 0));
    EXPECT(shows(TELEMETRY_GPU, TELEMETRY_WAIT, 0, 0));
    EXPECT(room_shows((Dht11Reading){.state = DHT11_WAIT}));
    EXPECT(shown_history[newest] == CPU_HISTORY_GAP);

    receive_frame("@CPU,037,056*B1\n@GPU,072,064*B5\n");
    MonitorApp_Poll();
    EXPECT(shows(TELEMETRY_CPU, TELEMETRY_LIVE, 37, 56));
    EXPECT(shows(TELEMETRY_GPU, TELEMETRY_LIVE, 72, 64));
    EXPECT(shown_history[newest] == 37);
    const unsigned gpu_draws = device_draws[TELEMETRY_GPU];

    // The UART callback posts a sample after the foreground takes its snapshot.
    advance_to(2999);
    pending_uart_frame = "@CPU,042,061*A9\n";
    MonitorApp_Poll();
    EXPECT(shows(TELEMETRY_CPU, TELEMETRY_LIVE, 37, 56));
    EXPECT(device_draws[TELEMETRY_GPU] == gpu_draws);
    MonitorApp_Poll();
    EXPECT(shows(TELEMETRY_CPU, TELEMETRY_LIVE, 42, 61));
    EXPECT(shows(TELEMETRY_GPU, TELEMETRY_NO_DATA, 0, 0));
    EXPECT(shown_history[newest - 1u] == 42 && shown_history[newest] == CPU_HISTORY_GAP);

    advance_to(5998);
    receive_frame("@CPU,037,056*00\n");
    MonitorApp_Poll();
    EXPECT(shows(TELEMETRY_CPU, TELEMETRY_LIVE, 42, 61));
    EXPECT(shown_history[newest] == CPU_HISTORY_GAP);
    advance_to(5999);
    receive_frame("@GPU,099,085*62\n");
    MonitorApp_Poll();
    EXPECT(shows(TELEMETRY_CPU, TELEMETRY_NO_DATA, 0, 0));
    EXPECT(shows(TELEMETRY_GPU, TELEMETRY_LIVE, 99, 85));
    EXPECT(shown_history[newest] == CPU_HISTORY_GAP);

    tick = 20000;
    start_app();
    MonitorApp_Poll();
    advance_to(22100);
    MonitorApp_Poll();
    EXPECT(sensor_port.mode == GPIO_MODE_OUTPUT_OD);
    EXPECT((EXTI->IMR & ROOM_TEST_DATA) == 0);
    EXPECT((sensor_port.output & ROOM_TEST_DATA) == 0);
    receive_frame("@CPU,042,061*A9\n");
    MonitorApp_Poll();
    EXPECT(shows(TELEMETRY_CPU, TELEMETRY_WAIT, 0, 0));
    advance_to(22119);
    MonitorApp_Poll();
    EXPECT(sensor_port.mode == GPIO_MODE_OUTPUT_OD);
    tick = 22120;
    DWT->CYCCNT = UINT32_MAX - 8000u;
    MonitorApp_Poll();
    EXPECT(sensor_port.mode == GPIO_MODE_IT_FALLING);
    EXPECT((EXTI->IMR & ROOM_TEST_DATA) != 0);
    EXPECT(shows(TELEMETRY_CPU, TELEMETRY_LIVE, 42, 61));
    EXPECT(shown_history[newest] == 42);

    // Priming across the cycle-counter wrap must not display a stale room sample.
    const uint8_t first_room[5] = {53, 0, 24, 4, 81};
    send_room_pulses(first_room, 78, 125);
    ++tick;
    MonitorApp_Poll();
    EXPECT(room_shows((Dht11Reading){.state = DHT11_WAIT}));
    EXPECT((EXTI->IMR & ROOM_TEST_DATA) == 0);
    receive_room_frame(24620, first_room);
    receive_frame("@GPU,072,064*B5\n");
    MonitorApp_Poll();
    EXPECT(room_shows((Dht11Reading){DHT11_LIVE, 244, 530}));
    EXPECT(shows(TELEMETRY_CPU, TELEMETRY_LIVE, 42, 61));
    EXPECT(shows(TELEMETRY_GPU, TELEMETRY_LIVE, 72, 64));

    const uint8_t bad_room[5] = {53, 0, 24, 4, 73};
    receive_room_frame(27120, bad_room);
    EXPECT(room_shows((Dht11Reading){.state = DHT11_NO_DATA}));
    const uint8_t next_room[5] = {48, 0, 10, 0x81, 187};
    receive_room_frame(29620, next_room);
    EXPECT(room_shows((Dht11Reading){.state = DHT11_NO_DATA}));
    receive_room_frame(32120, next_room);
    EXPECT(room_shows((Dht11Reading){DHT11_LIVE, -101, 480}));

    advance_to(34620);
    MonitorApp_Poll();
    send_room_pulses(first_room, 98, 102);
    ++tick;
    MonitorApp_Poll();
    EXPECT(room_shows((Dht11Reading){.state = DHT11_NO_DATA}));
    EXPECT((EXTI->IMR & ROOM_TEST_DATA) == 0);
    receive_room_frame(37120, first_room);
    const uint8_t hundredths_room[5] = {52, 41, 24, 12, 129};
    receive_room_frame(39620, hundredths_room);
    EXPECT(room_shows((Dht11Reading){DHT11_LIVE, 241, 524}));
    advance_to(42130);
    MonitorApp_Poll();
    EXPECT(room_shows((Dht11Reading){.state = DHT11_NO_DATA}));
    EXPECT((EXTI->IMR & ROOM_TEST_DATA) == 0);
    receive_frame("@CPU,037,056*B1\n");
    MonitorApp_Poll();
    EXPECT(shows(TELEMETRY_CPU, TELEMETRY_LIVE, 37, 56));

    // Missing TFT must not prevent the UART mailbox and the history from progressing.
    tick = 50000;
    panel_connected = false;
    start_app();
    MonitorApp_Poll();
    EXPECT(!backlight && init_attempts == 1);
    advance_to(50200);
    receive_frame("@CPU,037,056*B1\n");
    MonitorApp_Poll();
    EXPECT(!backlight && init_attempts == 1);
    panel_connected = true;
    advance_to(51500);
    MonitorApp_Poll();
    EXPECT(backlight && base_draws == 1 && init_attempts == 2);
    EXPECT(shows(TELEMETRY_CPU, TELEMETRY_LIVE, 37, 56));
    EXPECT(shown_history[newest - 1u] == 37 && shown_history[newest] == CPU_HISTORY_GAP);

    // Rendering can keep the foreground busy while UART frames cross a second boundary.
    tick = 70000;
    start_app();
    MonitorApp_Poll();
    tick = 70998;
    receive_frame("@CPU,037,056*B1\n");
    ++tick;
    receive_frame("@CPU,042,061*A9\n");
    tick = 71001;
    receive_frame("@CPU,037,056*B1\n");
    MonitorApp_Poll();
    EXPECT(shows(TELEMETRY_CPU, TELEMETRY_LIVE, 37, 56));
    EXPECT(shown_history[newest - 1u] == 42 && shown_history[newest] == 37);

    puts("Board logic: independent UART, DHT11 timing, chart across second boundaries, TFT retry passed");
    return 0;
}
