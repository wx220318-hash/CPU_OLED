#ifndef TFT_BUS_H
#define TFT_BUS_H

#include <stdbool.h>
#include <stdint.h>

void TftBus_Command(uint8_t command);
void TftBus_Data(uint16_t value);
uint16_t TftBus_Read(void);
void TftBus_Fill(unsigned count, uint16_t color);
void TftBus_Backlight(bool enabled);
void TftBus_DelayMs(uint32_t ms);

#endif
