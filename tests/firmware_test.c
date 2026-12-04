#include "cpu_monitor.h"

#include <stdio.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #condition); \
        return false; \
    } \
} while (0)

static unsigned feed(CpuFrameParser *parser, const char *bytes, CpuSample *sample)
{
    unsigned accepted = 0;
    for (; *bytes != '\0'; ++bytes) {
        if (CpuFrame_Push(parser, (uint8_t)*bytes, sample)) {
            ++accepted;
        }
    }
    return accepted;
}

static bool valid_frame_requires_terminator(void)
{
    CpuFrameParser parser = {0};
    CpuSample sample = {0};

    CHECK(feed(&parser, "@CPU,037,05", &sample) == 0);
    CHECK(feed(&parser, "6*B1", &sample) == 0);
    CHECK(feed(&parser, "\n", &sample) == 1);
    CHECK(sample.usage_percent == 37 && sample.temperature_celsius == 56);
    return true;
}

static bool rejects_corruption_and_recovers_at_fresh_marker(void)
{
    CpuFrameParser parser = {0};
    CpuSample sample = {0};

    CHECK(feed(&parser, "CPU,037,056*B1\n@CPU,037,056*B0\n", &sample) == 0);
    CHECK(feed(&parser, "@CPU,037,056*B1EXTRA\n\n", &sample) == 0);
    CHECK(feed(&parser, "@CPU,-01,056*12\n@CPU,101,056*5E\n@CPU,037,126*B1\n", &sample) == 0);
    CHECK(feed(&parser, "@CPU,037,@CPU,008,047*E8\n@CPU,000,000*B0\n", &sample) == 2);
    CHECK(sample.usage_percent == 0 && sample.temperature_celsius == 0);
    CHECK(feed(&parser, "@CPU,100,125*35\n", &sample) == 1);
    CHECK(sample.usage_percent == 100 && sample.temperature_celsius == 125);
    return true;
}

static bool reset_discards_an_interrupted_frame(void)
{
    CpuFrameParser parser = {0};
    CpuSample sample = {0};

    CHECK(feed(&parser, "@CPU,037,", &sample) == 0);
    CpuFrame_Reset(&parser);
    CHECK(feed(&parser, "056*B1\n", &sample) == 0);
    CHECK(feed(&parser, "@CPU,037,056*B1\n", &sample) == 1);
    return true;
}

static bool wait_expires_after_three_seconds_even_without_first_frame(void)
{
    CpuMonitor monitor = {0};
    CpuMonitor_Start(&monitor, 700);
    CHECK(CpuMonitor_Read(&monitor, 700).state == CPU_WAIT);
    CHECK(CpuMonitor_Read(&monitor, 3699).state == CPU_WAIT);
    CHECK(CpuMonitor_Read(&monitor, 3700).state == CPU_NO_DATA);
    return true;
}

static bool only_valid_samples_extend_deadline_and_timeout_clears_both_values(void)
{
    CpuMonitor monitor = {0};
    CpuFrameParser parser = {0};
    CpuSample sample = {0};
    CpuMonitor_Start(&monitor, 10);

    CHECK(feed(&parser, "@CPU,042,061*A9\n", &sample) == 1);
    CpuMonitor_Accept(&monitor, sample, 1010);
    CpuReading reading = CpuMonitor_Read(&monitor, 3999);
    CHECK(reading.state == CPU_LIVE);
    CHECK(reading.sample.usage_percent == 42 && reading.sample.temperature_celsius == 61);
    CHECK(feed(&parser, "@CPU,037,056*00\n", &sample) == 0);
    CHECK(CpuMonitor_Read(&monitor, 4009).state == CPU_LIVE);
    reading = CpuMonitor_Read(&monitor, 4010);
    CHECK(reading.state == CPU_NO_DATA);
    CHECK(reading.sample.usage_percent == 0 && reading.sample.temperature_celsius == 0);

    CHECK(feed(&parser, "@CPU,037,056*B1\n", &sample) == 1);
    CpuMonitor_Accept(&monitor, sample, 4100);
    CpuMonitor_Accept(&monitor, sample, 5100);
    CHECK(CpuMonitor_Read(&monitor, 8099).state == CPU_LIVE);
    CHECK(CpuMonitor_Read(&monitor, 8100).state == CPU_NO_DATA);
    return true;
}

static bool timeout_survives_tick_wrap_and_keeps_expired_state(void)
{
    CpuMonitor monitor = {0};
    const uint32_t start = UINT32_MAX - 1000u;
    const CpuSample sample = {76, 63};

    CpuMonitor_Start(&monitor, start);
    CHECK(CpuMonitor_Read(&monitor, start + 2999u).state == CPU_WAIT);
    CHECK(CpuMonitor_Read(&monitor, start + 3000u).state == CPU_NO_DATA);

    CpuMonitor_Accept(&monitor, sample, start);
    CHECK(CpuMonitor_Read(&monitor, start + 2999u).state == CPU_LIVE);
    CHECK(CpuMonitor_Read(&monitor, start + 3000u).state == CPU_NO_DATA);
    CHECK(CpuMonitor_Read(&monitor, start + 8u).state == CPU_NO_DATA);
    return true;
}

int main(void)
{
    const bool tests[] = {
        valid_frame_requires_terminator(),
        rejects_corruption_and_recovers_at_fresh_marker(),
        reset_discards_an_interrupted_frame(),
        wait_expires_after_three_seconds_even_without_first_frame(),
        only_valid_samples_extend_deadline_and_timeout_clears_both_values(),
        timeout_survives_tick_wrap_and_keeps_expired_state()
    };
    unsigned passed = 0;
    for (size_t index = 0; index < sizeof(tests) / sizeof(tests[0]); ++index) {
        passed += tests[index] ? 1u : 0u;
    }
    printf("Firmware protocol and monitor: %u/%zu passed\n", passed, sizeof(tests) / sizeof(tests[0]));
    return passed == sizeof(tests) / sizeof(tests[0]) ? 0 : 1;
}
