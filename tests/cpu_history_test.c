#include "cpu_history.h"

#include <stdio.h>

#define EXPECT(condition) do { if (!(condition)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #condition); return 1; \
} } while (0)

int main(void)
{
    CpuHistory history;
    const unsigned last = CPU_HISTORY_SECONDS - 1u;

    CpuHistory_Start(&history, 100);
    EXPECT(CpuHistory_At(&history, last) == CPU_HISTORY_GAP);
    EXPECT(CpuHistory_Record(&history, 0, 100));
    EXPECT(CpuHistory_At(&history, last) == 0);
    EXPECT(!CpuHistory_Record(&history, 0, 650));
    EXPECT(CpuHistory_Record(&history, 100, 800));
    EXPECT(CpuHistory_At(&history, last) == 100);
    EXPECT(!CpuHistory_Advance(&history, 1099));
    EXPECT(CpuHistory_Record(&history, 43, 1099));

    EXPECT(CpuHistory_Advance(&history, 1100));
    EXPECT(CpuHistory_At(&history, last - 1u) == 43);
    EXPECT(CpuHistory_At(&history, last) == CPU_HISTORY_GAP);
    EXPECT(!CpuHistory_Record(&history, 101, 1100));

    EXPECT(CpuHistory_Advance(&history, 59100));
    EXPECT(CpuHistory_At(&history, 0) == 43);
    EXPECT(CpuHistory_Advance(&history, 60100));
    EXPECT(CpuHistory_At(&history, 0) == CPU_HISTORY_GAP);
    EXPECT(CpuHistory_Record(&history, 25, 60100));
    EXPECT(CpuHistory_Advance(&history, 123100));
    for (unsigned i = 0; i < CPU_HISTORY_SECONDS; ++i) {
        EXPECT(CpuHistory_At(&history, i) == CPU_HISTORY_GAP);
    }

    const uint32_t before_wrap = UINT32_MAX - 250u;
    CpuHistory_Start(&history, before_wrap);
    EXPECT(CpuHistory_Record(&history, 65, before_wrap + 900u));
    EXPECT(CpuHistory_Advance(&history, before_wrap + 1000u));
    EXPECT(CpuHistory_At(&history, last - 1u) == 65);
    EXPECT(CpuHistory_At(&history, last) == CPU_HISTORY_GAP);
    EXPECT(CpuHistory_Record(&history, 73, before_wrap + 1000u));
    EXPECT(CpuHistory_At(&history, last) == 73);

    puts("CPU history: boundaries, gaps, rollover, window expiry passed");
    return 0;
}
