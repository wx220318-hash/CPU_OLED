#include "cpu_monitor.h"

enum { TELEMETRY_TIMEOUT_MS = 3000 };

void TelemetryMonitor_Start(TelemetryMonitor *monitor, uint32_t now_ms)
{
    monitor->reading = (TelemetryReading){.state = TELEMETRY_WAIT};
    monitor->since_ms = now_ms;
}

void TelemetryMonitor_Accept(TelemetryMonitor *monitor, TelemetrySample sample, uint32_t received_ms)
{
    monitor->reading = (TelemetryReading){.state = TELEMETRY_LIVE, .sample = sample};
    monitor->since_ms = received_ms;
}

TelemetryReading TelemetryMonitor_Read(TelemetryMonitor *monitor, uint32_t now_ms)
{
    if (monitor->reading.state != TELEMETRY_NO_DATA && (now_ms - monitor->since_ms) >= TELEMETRY_TIMEOUT_MS) {
        monitor->reading = (TelemetryReading){.state = TELEMETRY_NO_DATA};
    }
    return monitor->reading;
}
