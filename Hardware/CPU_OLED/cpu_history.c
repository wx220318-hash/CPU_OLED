#include "cpu_history.h"

#include <string.h>

enum { SECOND_MS = 1000 };

void CpuHistory_Start(CpuHistory *history, uint32_t now_ms)
{
    history->second_start_ms = now_ms;
    history->newest = 0;
    memset(history->usage, CPU_HISTORY_GAP, sizeof(history->usage));
}

bool CpuHistory_Advance(CpuHistory *history, uint32_t now_ms)
{
    const uint32_t seconds = (now_ms - history->second_start_ms) / SECOND_MS;
    if (seconds == 0) {
        return false;
    }

    history->second_start_ms += seconds * SECOND_MS;
    if (seconds >= CPU_HISTORY_SECONDS) {
        memset(history->usage, CPU_HISTORY_GAP, sizeof(history->usage));
        history->newest = 0;
        return true;
    }

    for (unsigned i = 0; i < seconds; ++i) {
        history->newest = (uint8_t)((history->newest + 1u) % CPU_HISTORY_SECONDS);
        history->usage[history->newest] = CPU_HISTORY_GAP;
    }
    return true;
}

bool CpuHistory_Record(CpuHistory *history, uint8_t usage, uint32_t received_ms)
{
    if (usage > 100u) {
        return false;
    }
    (void)CpuHistory_Advance(history, received_ms);
    if (history->usage[history->newest] == usage) {
        return false;
    }
    history->usage[history->newest] = usage;
    return true;
}

uint8_t CpuHistory_At(const CpuHistory *history, unsigned index)
{
    return index < CPU_HISTORY_SECONDS
        ? history->usage[(history->newest + 1u + index) % CPU_HISTORY_SECONDS]
        : CPU_HISTORY_GAP;
}
