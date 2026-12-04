#ifndef CPU_PROTOCOL_H
#define CPU_PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    TELEMETRY_CPU,
    TELEMETRY_GPU,
    TELEMETRY_DEVICE_COUNT
} TelemetryDevice;

typedef struct {
    uint8_t usage_percent;
    uint8_t temperature_celsius;
} TelemetrySample;

typedef struct {
    TelemetryDevice device;
    TelemetrySample sample;
} TelemetryFrame;

typedef struct {
    char body[14];
    uint8_t length;
    bool receiving;
} TelemetryParser;

void TelemetryParser_Reset(TelemetryParser *parser);
bool TelemetryParser_Push(TelemetryParser *parser, uint8_t byte, TelemetryFrame *frame);

#endif
