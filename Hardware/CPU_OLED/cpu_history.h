#ifndef CPU_HISTORY_H
#define CPU_HISTORY_H

#include <stdbool.h>
#include <stdint.h>

enum { CPU_HISTORY_SECONDS = 60, CPU_HISTORY_GAP = UINT8_MAX };

typedef struct {
    uint32_t second_start_ms;
    uint8_t newest;
    uint8_t usage[CPU_HISTORY_SECONDS];
} CpuHistory;

void CpuHistory_Start(CpuHistory *history, uint32_t now_ms);
bool CpuHistory_Advance(CpuHistory *history, uint32_t now_ms);
bool CpuHistory_Record(CpuHistory *history, uint8_t usage, uint32_t received_ms);
// Index 0 is the oldest second and index 59 is the current second.
uint8_t CpuHistory_At(const CpuHistory *history, unsigned index);

#endif
