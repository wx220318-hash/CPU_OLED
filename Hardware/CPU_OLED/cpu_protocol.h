#ifndef CPU_PROTOCOL_H
#define CPU_PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t usage_percent;
    uint8_t temperature_celsius;
} CpuSample;

typedef struct {
    char body[14];
    uint8_t length;
    bool receiving;
} CpuFrameParser;

void CpuFrame_Reset(CpuFrameParser *parser);
bool CpuFrame_Push(CpuFrameParser *parser, uint8_t byte, CpuSample *sample);

#endif
