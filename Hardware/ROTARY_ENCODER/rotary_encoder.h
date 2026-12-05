#ifndef ROTARY_ENCODER_H
#define ROTARY_ENCODER_H

#include <stdbool.h>
#include "stm32f1xx_hal.h"

typedef struct {
    GPIO_TypeDef *port;
    uint16_t pin_a;
    uint16_t pin_b;
    uint8_t previous;
    int8_t steps;
    volatile bool page_change;
} RotaryEncoder;

// Both phases use pull-up inputs on the same port and interrupt on both edges.
void RotaryEncoder_Start(RotaryEncoder *encoder, GPIO_TypeDef *port, uint16_t a, uint16_t b);
void RotaryEncoder_OnEdge(RotaryEncoder *encoder);
// With two pages an odd number of completed turns changes the active page.
bool RotaryEncoder_TakePageChange(RotaryEncoder *encoder);

#endif
