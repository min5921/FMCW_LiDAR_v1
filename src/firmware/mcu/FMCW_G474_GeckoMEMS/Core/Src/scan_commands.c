#include "scan_commands.h"
#include <stdbool.h>
#include <string.h>

delay_parse_result_t scan_parse_delay(const char *text, uint32_t current, uint32_t *result)
{
    uint32_t value = 0U;
    bool relative = false, subtract = false;
    if (strncmp(text, "DELAY", 5U) != 0 || (text[5] != ' ' && text[5] != '\0'))
        return DELAY_NOT_COMMAND;
    text += 5;
    while (*text == ' ') ++text;
    if (*text == '+' || *text == '-') {
        relative = true; subtract = *text == '-'; ++text;
    }
    if (*text < '0' || *text > '9') return DELAY_INVALID;
    while (*text >= '0' && *text <= '9') {
        uint32_t digit = (uint32_t)(*text - '0');
        if (value > (UINT32_MAX - digit) / 10U) return DELAY_INVALID;
        value = value * 10U + digit;
        ++text;
    }
    while (*text == ' ') ++text;
    if (*text != '\0') return DELAY_INVALID;
    if (relative) {
        if (subtract) {
            if (value > current) return DELAY_INVALID;
            value = current - value;
        } else {
            if (value > UINT32_MAX - current) return DELAY_INVALID;
            value += current;
        }
    }
    *result = value;
    return DELAY_VALID;
}
