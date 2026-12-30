#include "scan_commands.h"
#include "board_profile.h"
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

amplitude_parse_result_t scan_parse_y_amplitude(const char *text, uint16_t *result)
{
    uint16_t value, fractional_scale = 100U;
    uint8_t fractional_digits = 0U;
    if (text == NULL || strncmp(text, "YAMP", 4U) != 0 ||
        (text[4] != ' ' && text[4] != '\0')) return YAMP_NOT_COMMAND;
    text += 4;
    while (*text == ' ') ++text;
    /* Restrict the integer part before parsing to avoid unbounded integer
       accumulation/overflow; one is accepted only with a zero fraction. */
    if (*text != '0' && *text != '1') return YAMP_INVALID;
    value = *text == '1' ? 1000U : 0U;
    ++text;
    if (*text == '.') {
        ++text;
        while (*text >= '0' && *text <= '9') {
            if (fractional_digits >= 3U) return YAMP_INVALID;
            value = (uint16_t)(value + (uint16_t)(*text - '0') * fractional_scale);
            fractional_scale = (uint16_t)(fractional_scale / 10U);
            ++fractional_digits;
            ++text;
        }
        if (fractional_digits == 0U) return YAMP_INVALID;
    }
    while (*text == ' ') ++text;
    if (*text != '\0' || value > BOARD_Y_AMPLITUDE_MAX_PERMILLE || result == NULL)
        return YAMP_INVALID;
    *result = value;
    return YAMP_VALID;
}
