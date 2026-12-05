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

enum { ENCODER_TEST_A = 0x100, ENCODER_TEST_B = 0x200, ROOM_TEST_DATA = 0x400 };
static GPIO_TypeDef encoder_port = {.IDR = ENCODER_TEST_A | ENCODER_TEST_B};
static GPIO_TypeDef sensor_port = {.IDR = ROOM_TEST_DATA};
static Dht11 sensor;
static RotaryEncoder encoder;
static struct TestCoreDebug core_debug;
static struct TestDwt dwt;
static struct TestExti exti;
struct TestCoreDebug *const CoreDebug = &core_debug;
struct TestDwt *const DWT = &dwt;
struct TestExti *const EXTI = &exti;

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

static void start_app(void)
{
    uart.RxState = HAL_UART_STATE_READY;
    sensor_port.mode = GPIO_MODE_IT_FALLING;
    sensor_port.output = ROOM_TEST_DATA;
    encoder_port.IDR = ENCODER_TEST_A | ENCODER_TEST_B;
    RotaryEncoder_Start(&encoder, &encoder_port, ENCODER_TEST_A, ENCODER_TEST_B);
    Dht11_Start(&sensor, &sensor_port, ROOM_TEST_DATA);
    MonitorApp_Start(&uart, &bus, &encoder, &sensor);
}

static void advance_to(uint32_t target)
{
    while (tick + 1u < target) {
        ++tick;
        MonitorApp_Poll();
    }
    tick = target;
}

static void encoder_edge(unsigned phase)
{
    encoder_port.IDR = ((phase & 2u) ? ENCODER_TEST_A : 0u) |
                       ((phase & 1u) ? ENCODER_TEST_B : 0u);
    RotaryEncoder_OnEdge(&encoder);
}

static void encoder_phase(unsigned phase)
{
    encoder_edge(phase);
    MonitorApp_Poll();
}

static void rotate_forward(void)
{
    encoder_phase(2);
    encoder_phase(0);
    encoder_phase(1);
    encoder_phase(3);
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


static bool room_shows(Dht11Reading reading)
{
    OledFrame expected;
    MonitorScreen_RenderRoom(&expected, reading);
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

    start_app();
    MonitorApp_Poll();
    EXPECT(shows(wait, wait));

    receive_frame("@CPU,037,056*B1\n");
    MonitorApp_Poll();
    EXPECT(shows(first_cpu, wait));

    // The interrupt publishes a sample at 2999 just after the foreground
    // takes the snapshot. The clock then reaches the old deadline.
    advance_to(2999);
    pending_uart_frame = "@CPU,042,061*A9\n";
    MonitorApp_Poll();
    EXPECT(shows(first_cpu, wait));
    MonitorApp_Poll();
    EXPECT(shows(newer_cpu, expired));

    advance_to(5998);
    receive_frame("@CPU,037,056*00\n");
    MonitorApp_Poll();
    EXPECT(shows(newer_cpu, expired));

    advance_to(5999);
    MonitorApp_Poll();
    EXPECT(shows(expired, expired));

    receive_frame("@CPU,037,056*B1\n");
    MonitorApp_Poll();
    EXPECT(shows(first_cpu, expired));
    const OledFrame cpu_only = display_ram;

    advance_to(6100);
    receive_frame("@CPU,037,056*B1\n@GPU,072,064*B5\n");
    MonitorApp_Poll();
    EXPECT(memcmp(&display_ram, &cpu_only, sizeof(cpu_only)) != 0);
    EXPECT(shows(first_cpu, first_gpu));

    advance_to(9099);
    receive_frame("@CPU,037,056*B1\n@GPU,072,064*00\n");
    MonitorApp_Poll();
    EXPECT(shows(first_cpu, first_gpu));
    advance_to(9100);
    MonitorApp_Poll();
    EXPECT(memcmp(&display_ram, &cpu_only, sizeof(cpu_only)) == 0);

    advance_to(9500);
    receive_frame("@GPU,099,085*62\n");
    MonitorApp_Poll();
    EXPECT(shows(first_cpu, newer_gpu));
    advance_to(12099);
    MonitorApp_Poll();
    EXPECT(shows(expired, newer_gpu));
    advance_to(12500);
    MonitorApp_Poll();
    EXPECT(shows(expired, expired));

    // A partial turn and its reversal must leave the PC page selected.
    encoder_phase(2);
    EXPECT(shows(expired, expired));
    encoder_phase(3);
    EXPECT(shows(expired, expired));

    // Two simultaneous phase changes do not form a valid quadrature step.
    encoder_phase(0);
    encoder_phase(3);
    EXPECT(shows(expired, expired));

    // Multiple completed steps may arrive before the foreground redraws.
    for (unsigned turn = 0; turn < 2; ++turn) {
        encoder_edge(2);
        encoder_edge(0);
        encoder_edge(1);
        encoder_edge(3);
    }
    MonitorApp_Poll();
    EXPECT(shows(expired, expired));


    // Start again with a newly powered room sensor.
    tick = 20000;
    start_app();
    MonitorApp_Poll();
    EXPECT(shows(wait, wait));
    const OledFrame pc_wait = display_ram;
    rotate_forward();
    EXPECT(room_shows((Dht11Reading){.state = DHT11_WAIT}));
    EXPECT(memcmp(&pc_wait, &display_ram, sizeof(pc_wait)) != 0);

    advance_to(22100);
    MonitorApp_Poll();
    EXPECT(sensor_port.mode == GPIO_MODE_OUTPUT_OD);
    EXPECT((EXTI->IMR & ROOM_TEST_DATA) == 0);
    EXPECT((sensor_port.output & ROOM_TEST_DATA) == 0);
    advance_to(22119);
    MonitorApp_Poll();
    EXPECT(sensor_port.mode == GPIO_MODE_OUTPUT_OD);
    tick = 22120;
    DWT->CYCCNT = UINT32_MAX - 8000u;
    MonitorApp_Poll();
    EXPECT(sensor_port.mode == GPIO_MODE_IT_FALLING);
    EXPECT((EXTI->IMR & ROOM_TEST_DATA) != 0);
    // The priming exchange crosses the 32-bit cycle counter wrap.
    const uint8_t first_room[5] = {53, 0, 24, 4, 81};
    send_room_pulses(first_room, 78, 125);
    ++tick;
    MonitorApp_Poll();
    EXPECT(room_shows((Dht11Reading){.state = DHT11_WAIT}));
    EXPECT((EXTI->IMR & ROOM_TEST_DATA) == 0);
    receive_room_frame(24620, first_room);
    const Dht11Reading room_live = {DHT11_LIVE, 244, 530};
    EXPECT(room_shows(room_live));
    const OledFrame room_frame = display_ram;

    // PC UART data keeps arriving while the room page is visible.
    receive_frame("@CPU,042,061*A9\n@GPU,099,085*62\n");
    MonitorApp_Poll();
    EXPECT(room_shows(room_live));
    encoder_phase(1);
    encoder_phase(0);
    encoder_phase(2);
    encoder_phase(3);
    EXPECT(shows(newer_cpu, newer_gpu));
    rotate_forward();
    EXPECT(room_shows(room_live));

    // A checksum error must clear old numbers. A subsequent exchange primes
    // the sensor again, and the next valid frame restores the reading.
    const uint8_t bad_room[5] = {53, 0, 24, 4, 73};
    receive_room_frame(27120, bad_room);
    EXPECT(room_shows((Dht11Reading){.state = DHT11_NO_DATA}));
    EXPECT(memcmp(&room_frame, &display_ram, sizeof(room_frame)) != 0);
    const uint8_t next_room[5] = {48, 0, 10, 0x81, 187};
    receive_room_frame(29620, next_room);
    EXPECT(room_shows((Dht11Reading){.state = DHT11_NO_DATA}));
    receive_room_frame(32120, next_room);
    EXPECT(room_shows((Dht11Reading){DHT11_LIVE, -101, 480}));
    EXPECT(memcmp(&room_frame, &display_ram, sizeof(room_frame)) != 0);

    // Even a checksum-correct response with malformed bit times is rejected.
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

    // A missing response times out, without freezing the PC display page.
    advance_to(42130);
    MonitorApp_Poll();
    EXPECT(room_shows((Dht11Reading){.state = DHT11_NO_DATA}));
    EXPECT((EXTI->IMR & ROOM_TEST_DATA) == 0);
    rotate_forward();
    EXPECT(shows(expired, expired));
    receive_frame("@CPU,037,056*B1\n");
    MonitorApp_Poll();
    EXPECT(shows(first_cpu, expired));


    puts("Board logic with simulated UART, OLED, encoder and DHT11: passed");
    return 0;
}
