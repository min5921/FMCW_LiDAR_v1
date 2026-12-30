#ifndef SCAN_COMMANDS_H
#define SCAN_COMMANDS_H

#include <stdint.h>

typedef enum { DELAY_NOT_COMMAND, DELAY_INVALID, DELAY_VALID } delay_parse_result_t;
/* DELAY 500: absolute. DELAY +10 / -1: relative to the last requested value. */
delay_parse_result_t scan_parse_delay(const char *command, uint32_t requested_us, uint32_t *result_us);

typedef enum { YAMP_NOT_COMMAND, YAMP_INVALID, YAMP_VALID } amplitude_parse_result_t;
/* YAMP 0.300: normalized symmetric amplitude, absolute 0..1.000 only. */
amplitude_parse_result_t scan_parse_y_amplitude(const char *command, uint16_t *result_permille);

#endif
