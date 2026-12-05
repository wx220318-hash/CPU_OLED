#ifndef DHT11_H
#define DHT11_H

#include <stdbool.h>
#include "stm32f1xx_hal.h"

typedef enum {
    DHT11_WAIT,
    DHT11_LIVE,
    DHT11_NO_DATA,
} Dht11State;

typedef struct {
    Dht11State state;
    int16_t temperature_tenths;
    uint16_t humidity_tenths;
} Dht11Reading;

typedef enum {
    DHT11_IDLE,
    DHT11_START_LOW,
    DHT11_RECEIVING,
    DHT11_FRAME_READY,
    DHT11_FRAME_INVALID,
} Dht11Phase;

typedef struct {
    GPIO_TypeDef *port;
    uint16_t pin;
    uint32_t cycles_per_us;
    uint32_t request_ms;
    uint32_t receive_ms;
    uint32_t edge_cycles;
    uint8_t edges;
    volatile Dht11Phase phase;
    volatile uint8_t bytes[5];
    bool primed;
    Dht11Reading reading;
} Dht11;

// Enable falling-edge EXTI for this pin and forward its callback to the driver.
void Dht11_Start(Dht11 *sensor, GPIO_TypeDef *port, uint16_t pin);
void Dht11_OnFallingEdge(Dht11 *sensor);
// Returns false while holding DATA low. Defer long foreground operations then.
bool Dht11_Poll(Dht11 *sensor, uint32_t now_ms);
Dht11Reading Dht11_Read(const Dht11 *sensor);

#endif
