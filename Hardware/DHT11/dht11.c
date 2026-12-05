#include "dht11.h"

enum {
    DHT_POWER_UP_MS = 2100,
    DHT_SAMPLE_MS = 2500,
    DHT_START_MS = 20,
    DHT_RESPONSE_TIMEOUT_MS = 9,
    DHT_DATA_BITS = 40,
    DHT_ACK_EDGES = 2,
    DHT_ZERO_MIN_US = 65,
    DHT_ZERO_MAX_US = 92,
    DHT_ONE_MIN_US = 110,
    DHT_ONE_MAX_US = 145,
};

static void listen_on_data_pin(Dht11 *sensor)
{
    GPIO_InitTypeDef gpio = {
        .Pin = sensor->pin,
        .Mode = GPIO_MODE_IT_FALLING,
        .Pull = GPIO_PULLUP,
    };
    HAL_GPIO_Init(sensor->port, &gpio);
}

static void finish_capture(Dht11 *sensor, Dht11Phase result)
{
    EXTI->IMR &= ~(uint32_t)sensor->pin;
    sensor->phase = result;
}

void Dht11_Start(Dht11 *sensor, GPIO_TypeDef *port, uint16_t pin)
{
    *sensor = (Dht11){
        .port = port,
        .pin = pin,
        .cycles_per_us = HAL_RCC_GetHCLKFreq() / 1000000u,
        .request_ms = HAL_GetTick() - (DHT_SAMPLE_MS - DHT_POWER_UP_MS),
        .reading = {.state = DHT11_WAIT},
    };
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    listen_on_data_pin(sensor);
    finish_capture(sensor, DHT11_IDLE);
}

static void start_request(Dht11 *sensor)
{
    GPIO_InitTypeDef gpio = {
        .Pin = sensor->pin,
        .Mode = GPIO_MODE_OUTPUT_OD,
        .Pull = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_LOW,
    };
    HAL_GPIO_WritePin(sensor->port, sensor->pin, GPIO_PIN_RESET);
    HAL_GPIO_Init(sensor->port, &gpio);
    sensor->request_ms = HAL_GetTick();
    sensor->phase = DHT11_START_LOW;
}

static void release_data_pin(Dht11 *sensor, uint32_t now_ms)
{
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    __HAL_GPIO_EXTI_CLEAR_IT(sensor->pin);
    sensor->edges = 0;
    for (unsigned index = 0; index < sizeof(sensor->bytes); ++index) {
        sensor->bytes[index] = 0;
    }
    sensor->edge_cycles = DWT->CYCCNT;
    sensor->receive_ms = now_ms;
    sensor->phase = DHT11_RECEIVING;
    listen_on_data_pin(sensor);
    __set_PRIMASK(interrupt_mask);
}

void Dht11_OnFallingEdge(Dht11 *sensor)
{
    if (sensor->phase != DHT11_RECEIVING) {
        return;
    }

    const uint32_t now_cycles = DWT->CYCCNT;
    const uint32_t elapsed = now_cycles - sensor->edge_cycles;
    const uint32_t one_us = sensor->cycles_per_us;
    sensor->edge_cycles = now_cycles;

    const unsigned edge = sensor->edges;
    if (edge == 0) {
        if (elapsed > 125u * one_us) {
            finish_capture(sensor, DHT11_FRAME_INVALID);
            return;
        }
    } else if (edge == 1) {
        if (elapsed < 120u * one_us || elapsed > 220u * one_us) {
            finish_capture(sensor, DHT11_FRAME_INVALID);
            return;
        }
    } else {
        // From falling edge to falling edge, a bit includes its fixed low interval.
        const bool zero = elapsed >= DHT_ZERO_MIN_US * one_us && elapsed <= DHT_ZERO_MAX_US * one_us;
        const bool one = elapsed >= DHT_ONE_MIN_US * one_us && elapsed <= DHT_ONE_MAX_US * one_us;
        if (!zero && !one) {
            finish_capture(sensor, DHT11_FRAME_INVALID);
            return;
        }
        const unsigned byte = (edge - DHT_ACK_EDGES) / 8u;
        const unsigned bit = one ? 1u : 0u;
        sensor->bytes[byte] = (uint8_t)((sensor->bytes[byte] << 1u) | bit);
    }

    ++sensor->edges;
    if (sensor->edges == DHT_ACK_EDGES + DHT_DATA_BITS) {
        finish_capture(sensor, DHT11_FRAME_READY);
    }
}

static int fraction_in_tenths(unsigned fraction)
{
    // The older format transmits one decimal digit. Larger values are hundredths.
    return fraction < 10u ? (int)fraction : (int)((fraction + 5u) / 10u);
}

static Dht11Reading decode_reading(const Dht11 *sensor)
{
    const uint8_t humidity_whole = sensor->bytes[0];
    const uint8_t humidity_fraction = sensor->bytes[1];
    const uint8_t temperature_whole = sensor->bytes[2];
    const uint8_t temperature_fraction_and_sign = sensor->bytes[3];
    const uint8_t checksum = (uint8_t)(humidity_whole + humidity_fraction +
                                      temperature_whole + temperature_fraction_and_sign);
    const int temperature_fraction = temperature_fraction_and_sign & 0x7f;
    const int humidity = humidity_whole * 10 + fraction_in_tenths(humidity_fraction);
    const int magnitude = temperature_whole * 10 + fraction_in_tenths((unsigned)temperature_fraction);
    const int temperature = (temperature_fraction_and_sign & 0x80u) ? -magnitude : magnitude;
    if (sensor->bytes[4] != checksum || humidity_fraction > 99 || temperature_fraction > 99 ||
        humidity > 1000 || temperature < -200 || temperature > 600) {
        return (Dht11Reading){.state = DHT11_NO_DATA};
    }

    return (Dht11Reading){
        .state = DHT11_LIVE,
        .temperature_tenths = (int16_t)temperature,
        .humidity_tenths = (uint16_t)humidity,
    };
}

bool Dht11_Poll(Dht11 *sensor, uint32_t now_ms)
{
    switch (sensor->phase) {
    case DHT11_IDLE:
        if ((now_ms - sensor->request_ms) < DHT_SAMPLE_MS) {
            return true;
        }
        start_request(sensor);
        return false;
    case DHT11_START_LOW:
        if ((now_ms - sensor->request_ms) < DHT_START_MS) {
            return false;
        }
        release_data_pin(sensor, now_ms);
        return true;
    case DHT11_RECEIVING:
        if ((now_ms - sensor->receive_ms) < DHT_RESPONSE_TIMEOUT_MS) {
            return true;
        }
        // An edge may have completed the frame just before the timeout.
        const uint32_t interrupt_mask = __get_PRIMASK();
        __disable_irq();
        if (sensor->phase == DHT11_RECEIVING) {
            finish_capture(sensor, DHT11_FRAME_INVALID);
        }
        __set_PRIMASK(interrupt_mask);
        break;
    case DHT11_FRAME_READY:
    case DHT11_FRAME_INVALID:
        break;
    }

    const Dht11Reading reading = sensor->phase == DHT11_FRAME_READY
        ? decode_reading(sensor)
        : (Dht11Reading){.state = DHT11_NO_DATA};
    // Each request returns the previous conversion and starts a new one.
    if (sensor->primed || reading.state != DHT11_LIVE) {
        sensor->reading = reading;
    }
    sensor->primed = reading.state == DHT11_LIVE;
    sensor->phase = DHT11_IDLE;
    return true;
}

Dht11Reading Dht11_Read(const Dht11 *sensor)
{
    return sensor->reading;
}
