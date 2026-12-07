#ifndef MONITOR_SCREEN_H
#define MONITOR_SCREEN_H

#include "cpu_history.h"
#include "cpu_monitor.h"
#include "dht11.h"

void MonitorScreen_DrawBase(void);
void MonitorScreen_DrawDevice(TelemetryDevice device, TelemetryReading reading);
void MonitorScreen_DrawRoom(Dht11Reading reading);
void MonitorScreen_DrawHistory(const CpuHistory *history);

#endif
