#ifndef CPU_MONITOR_H
#define CPU_MONITOR_H

#include "cpu_protocol.h"

typedef enum {
    TELEMETRY_WAIT,
    TELEMETRY_LIVE,
    TELEMETRY_NO_DATA
} TelemetryState;

typedef struct {
    TelemetryState state;
    TelemetrySample sample;
} TelemetryReading;

typedef struct {
    TelemetryReading reading;
    uint32_t since_ms;
} TelemetryMonitor;

void TelemetryMonitor_Start(TelemetryMonitor *monitor, uint32_t now_ms);
void TelemetryMonitor_Accept(TelemetryMonitor *monitor, TelemetrySample sample, uint32_t received_ms);
TelemetryReading TelemetryMonitor_Read(TelemetryMonitor *monitor, uint32_t now_ms);

#endif
