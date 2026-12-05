#include "rotary_encoder.h"

enum { EDGES_PER_STEP = 4 };

static uint8_t phase_levels(const RotaryEncoder *encoder)
{
    const uint32_t levels = encoder->port->IDR;
    return (uint8_t)(((levels & encoder->pin_a) ? 2u : 0u) |
                     ((levels & encoder->pin_b) ? 1u : 0u));
}

void RotaryEncoder_Start(RotaryEncoder *encoder, GPIO_TypeDef *port, uint16_t a, uint16_t b)
{
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    *encoder = (RotaryEncoder){.port = port, .pin_a = a, .pin_b = b};
    encoder->previous = phase_levels(encoder);
    __set_PRIMASK(interrupt_mask);
}

void RotaryEncoder_OnEdge(RotaryEncoder *encoder)
{
    if (!encoder->port) {
        return;
    }
    static const int8_t transitions[4][4] = {
        { 0,  1, -1,  0},
        {-1,  0,  0,  1},
        { 1,  0,  0, -1},
        { 0, -1,  1,  0},
    };
    const uint8_t previous = encoder->previous;
    const uint8_t current = phase_levels(encoder);
    encoder->previous = current;
    if ((previous ^ current) == 3u) {
        encoder->steps = 0;
        return;
    }

    encoder->steps += transitions[previous][current];
    if (encoder->steps == EDGES_PER_STEP || encoder->steps == -EDGES_PER_STEP) {
        encoder->steps = 0;
        encoder->page_change = !encoder->page_change;
    }
}

bool RotaryEncoder_TakePageChange(RotaryEncoder *encoder)
{
    if (!encoder->page_change) {
        return false;
    }
    const uint32_t interrupt_mask = __get_PRIMASK();
    __disable_irq();
    const bool changed = encoder->page_change;
    encoder->page_change = false;
    __set_PRIMASK(interrupt_mask);
    return changed;
}
