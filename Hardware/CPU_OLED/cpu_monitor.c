#include "cpu_monitor.h"

enum { CPU_TIMEOUT_MS = 3000 };

void CpuMonitor_Start(CpuMonitor *monitor, uint32_t now_ms)
{
    monitor->reading = (CpuReading){.state = CPU_WAIT};
    monitor->since_ms = now_ms;
}

void CpuMonitor_Accept(CpuMonitor *monitor, CpuSample sample, uint32_t received_ms)
{
    monitor->reading = (CpuReading){.state = CPU_LIVE, .sample = sample};
    monitor->since_ms = received_ms;
}

CpuReading CpuMonitor_Read(CpuMonitor *monitor, uint32_t now_ms)
{
    if (monitor->reading.state != CPU_NO_DATA && (now_ms - monitor->since_ms) >= CPU_TIMEOUT_MS) {
        monitor->reading = (CpuReading){.state = CPU_NO_DATA};
    }
    return monitor->reading;
}
