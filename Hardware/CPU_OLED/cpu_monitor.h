#ifndef CPU_MONITOR_H
#define CPU_MONITOR_H

#include "cpu_protocol.h"

typedef enum {
    CPU_WAIT,
    CPU_LIVE,
    CPU_NO_DATA
} CpuScreenState;

typedef struct {
    CpuScreenState state;
    CpuSample sample;
} CpuReading;

typedef struct {
    CpuReading reading;
    uint32_t since_ms;
} CpuMonitor;

void CpuMonitor_Start(CpuMonitor *monitor, uint32_t now_ms);
void CpuMonitor_Accept(CpuMonitor *monitor, CpuSample sample, uint32_t received_ms);
CpuReading CpuMonitor_Read(CpuMonitor *monitor, uint32_t now_ms);

#endif
