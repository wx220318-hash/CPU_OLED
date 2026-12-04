#ifndef MONITOR_SCREEN_H
#define MONITOR_SCREEN_H

#include "cpu_monitor.h"
#include "oled_frame.h"

void MonitorScreen_Render(OledFrame *frame, CpuReading reading);

#endif
