#ifndef MONITOR_APP_H
#define MONITOR_APP_H

#include "dht11.h"

void MonitorApp_Start(UART_HandleTypeDef *uart, Dht11 *sensor);
void MonitorApp_Poll(void);

#endif
