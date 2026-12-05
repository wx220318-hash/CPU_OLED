#ifndef MONITOR_APP_H
#define MONITOR_APP_H

#include "dht11.h"
#include "rotary_encoder.h"

void MonitorApp_Start(UART_HandleTypeDef *uart, I2C_HandleTypeDef *i2c,
                      RotaryEncoder *encoder, Dht11 *sensor);
void MonitorApp_Poll(void);

#endif
