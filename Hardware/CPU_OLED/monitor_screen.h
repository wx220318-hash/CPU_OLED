#ifndef MONITOR_SCREEN_H
#define MONITOR_SCREEN_H

#include "cpu_monitor.h"
#include "dht11.h"
#include "oled_frame.h"

void MonitorScreen_Render(OledFrame *frame, const TelemetryReading readings[TELEMETRY_DEVICE_COUNT]);

void MonitorScreen_RenderRoom(OledFrame *frame, Dht11Reading reading);

#endif
