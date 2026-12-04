#include "cpu_monitor.h"

#include <stdio.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #condition); \
        return false; \
    } \
} while (0)

static unsigned feed(TelemetryParser *parser, const char *bytes, TelemetryFrame *frame)
{
    unsigned accepted = 0;
    for (; *bytes != '\0'; ++bytes) {
        if (TelemetryParser_Push(parser, (uint8_t)*bytes, frame)) {
            ++accepted;
        }
    }
    return accepted;
}

static bool valid_frame_requires_terminator(void)
{
    TelemetryParser parser = {0};
    TelemetryFrame frame = {0};

    CHECK(feed(&parser, "@CPU,037,05", &frame) == 0);
    CHECK(feed(&parser, "6*B1", &frame) == 0);
    CHECK(feed(&parser, "\n", &frame) == 1);
    CHECK(frame.device == TELEMETRY_CPU);
    CHECK(frame.sample.usage_percent == 37 && frame.sample.temperature_celsius == 56);
    return true;
}

static bool rejects_corruption_and_recovers_at_fresh_marker(void)
{
    TelemetryParser parser = {0};
    TelemetryFrame frame = {0};

    CHECK(feed(&parser, "CPU,037,056*B1\n@CPU,037,056*B0\n", &frame) == 0);
    CHECK(feed(&parser, "@CPU,037,056*B1EXTRA\n\n", &frame) == 0);
    CHECK(feed(&parser, "@CPU,-01,056*12\n@CPU,101,056*5E\n@CPU,037,126*B1\n", &frame) == 0);
    CHECK(feed(&parser, "@CPU,037,@CPU,008,047*E8\n@CPU,000,000*B0\n", &frame) == 2);
    CHECK(frame.sample.usage_percent == 0 && frame.sample.temperature_celsius == 0);
    CHECK(feed(&parser, "@CPU,100,125*35\n", &frame) == 1);
    CHECK(frame.sample.usage_percent == 100 && frame.sample.temperature_celsius == 125);
    return true;
}

static bool accepts_gpu_zero_load_and_rejects_unknown_or_invalid_frames(void)
{
    TelemetryParser parser = {0};
    TelemetryFrame frame = {0};

    CHECK(feed(&parser, "@GPU,101,064*13\n@GPU,072,126*84\n@XPU,072,064*E7\n", &frame) == 0);
    CHECK(feed(&parser, "@GPU,000,052*83\n", &frame) == 1);
    CHECK(frame.device == TELEMETRY_GPU);
    CHECK(frame.sample.usage_percent == 0 && frame.sample.temperature_celsius == 52);
    CHECK(feed(&parser, "@CPU,042,061*A9\n", &frame) == 1);
    CHECK(frame.device == TELEMETRY_CPU);
    CHECK(frame.sample.usage_percent == 42 && frame.sample.temperature_celsius == 61);
    return true;
}

static bool reset_discards_an_interrupted_frame(void)
{
    TelemetryParser parser = {0};
    TelemetryFrame frame = {0};

    CHECK(feed(&parser, "@CPU,037,", &frame) == 0);
    TelemetryParser_Reset(&parser);
    CHECK(feed(&parser, "056*B1\n", &frame) == 0);
    CHECK(feed(&parser, "@CPU,037,056*B1\n", &frame) == 1);
    return true;
}

static bool wait_expires_after_three_seconds_even_without_first_frame(void)
{
    TelemetryMonitor monitor = {0};
    TelemetryMonitor_Start(&monitor, 700);
    CHECK(TelemetryMonitor_Read(&monitor, 700).state == TELEMETRY_WAIT);
    CHECK(TelemetryMonitor_Read(&monitor, 3699).state == TELEMETRY_WAIT);
    CHECK(TelemetryMonitor_Read(&monitor, 3700).state == TELEMETRY_NO_DATA);
    return true;
}

static bool only_valid_samples_extend_deadline_and_timeout_clears_both_values(void)
{
    TelemetryMonitor monitor = {0};
    TelemetryParser parser = {0};
    TelemetryFrame frame = {0};
    TelemetryMonitor_Start(&monitor, 10);

    CHECK(feed(&parser, "@CPU,042,061*A9\n", &frame) == 1);
    TelemetryMonitor_Accept(&monitor, frame.sample, 1010);
    TelemetryReading reading = TelemetryMonitor_Read(&monitor, 3999);
    CHECK(reading.state == TELEMETRY_LIVE);
    CHECK(reading.sample.usage_percent == 42 && reading.sample.temperature_celsius == 61);
    CHECK(feed(&parser, "@CPU,037,056*00\n", &frame) == 0);
    CHECK(TelemetryMonitor_Read(&monitor, 4009).state == TELEMETRY_LIVE);
    reading = TelemetryMonitor_Read(&monitor, 4010);
    CHECK(reading.state == TELEMETRY_NO_DATA);
    CHECK(reading.sample.usage_percent == 0 && reading.sample.temperature_celsius == 0);

    CHECK(feed(&parser, "@CPU,037,056*B1\n", &frame) == 1);
    TelemetryMonitor_Accept(&monitor, frame.sample, 4100);
    TelemetryMonitor_Accept(&monitor, frame.sample, 5100);
    CHECK(TelemetryMonitor_Read(&monitor, 8099).state == TELEMETRY_LIVE);
    CHECK(TelemetryMonitor_Read(&monitor, 8100).state == TELEMETRY_NO_DATA);
    return true;
}

static bool timeout_survives_tick_wrap_and_keeps_expired_state(void)
{
    TelemetryMonitor monitor = {0};
    const uint32_t start = UINT32_MAX - 1000u;
    const TelemetrySample sample = {76, 63};

    TelemetryMonitor_Start(&monitor, start);
    CHECK(TelemetryMonitor_Read(&monitor, start + 2999u).state == TELEMETRY_WAIT);
    CHECK(TelemetryMonitor_Read(&monitor, start + 3000u).state == TELEMETRY_NO_DATA);

    TelemetryMonitor_Accept(&monitor, sample, start);
    CHECK(TelemetryMonitor_Read(&monitor, start + 2999u).state == TELEMETRY_LIVE);
    CHECK(TelemetryMonitor_Read(&monitor, start + 3000u).state == TELEMETRY_NO_DATA);
    CHECK(TelemetryMonitor_Read(&monitor, start + 8u).state == TELEMETRY_NO_DATA);
    return true;
}

int main(void)
{
    const bool tests[] = {
        valid_frame_requires_terminator(),
        rejects_corruption_and_recovers_at_fresh_marker(),
        accepts_gpu_zero_load_and_rejects_unknown_or_invalid_frames(),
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
