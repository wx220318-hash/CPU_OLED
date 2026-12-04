#ifndef MONITOR_APP_H
#define MONITOR_APP_H

#include "stm32f1xx_hal.h"

void MonitorApp_Start(UART_HandleTypeDef *uart, I2C_HandleTypeDef *i2c);
void MonitorApp_Poll(void);

#endif
