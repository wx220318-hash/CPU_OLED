#include "cpu_protocol.h"

#include <stddef.h>
#include <string.h>

enum { PAYLOAD_LENGTH = 11 };

static uint8_t payload_crc(const char *payload)
{
    uint8_t crc = 0;
    for (size_t index = 0; index < PAYLOAD_LENGTH; ++index) {
        crc ^= (uint8_t)payload[index];
        for (unsigned bit = 0; bit < 8; ++bit) {
            const bool high_bit = (crc & 0x80u) != 0;
            crc = (uint8_t)(crc << 1);
            if (high_bit) {
                crc ^= 0x07u;
            }
        }
    }
    return crc;
}

static int hex_digit(char character)
{
    if (character >= '0' && character <= '9') {
        return character - '0';
    }
    if (character >= 'A' && character <= 'F') {
        return character - 'A' + 10;
    }
    return -1;
}

static bool parse_decimal(const char *digits, unsigned maximum, uint8_t *result)
{
    unsigned value = 0;
    for (unsigned index = 0; index < 3; ++index) {
        if (digits[index] < '0' || digits[index] > '9') {
            return false;
        }
        value = value * 10u + (unsigned)(digits[index] - '0');
    }
    if (value > maximum) {
        return false;
    }
    *result = (uint8_t)value;
    return true;
}

static bool parse_body(const char *body, TelemetryFrame *frame)
{
    if (memcmp(body + 1, "PU,", 3) != 0 || body[7] != ',' || body[PAYLOAD_LENGTH] != '*') {
        return false;
    }

    TelemetryFrame result;
    switch (body[0]) {
    case 'C': result.device = TELEMETRY_CPU; break;
    case 'G': result.device = TELEMETRY_GPU; break;
    default: return false;
    }

    const int high = hex_digit(body[PAYLOAD_LENGTH + 1]);
    const int low = hex_digit(body[PAYLOAD_LENGTH + 2]);
    if (high < 0 || low < 0 || payload_crc(body) != (uint8_t)(high * 16 + low)) {
        return false;
    }

    if (!parse_decimal(body + 4, 100, &result.sample.usage_percent) ||
        !parse_decimal(body + 8, 125, &result.sample.temperature_celsius)) {
        return false;
    }

    *frame = result;
    return true;
}

void TelemetryParser_Reset(TelemetryParser *parser)
{
    parser->length = 0;
    parser->receiving = false;
}

bool TelemetryParser_Push(TelemetryParser *parser, uint8_t byte, TelemetryFrame *frame)
{
    if (byte == '@') {
        parser->length = 0;
        parser->receiving = true;
        return false;
    }
    if (!parser->receiving) {
        return false;
    }
    if (byte == '\n') {
        parser->receiving = false;
        return parser->length == sizeof(parser->body) && parse_body(parser->body, frame);
    }
    if (parser->length == sizeof(parser->body)) {
        TelemetryParser_Reset(parser);
        return false;
    }

    parser->body[parser->length++] = (char)byte;
    return false;
}
