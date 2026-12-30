#ifndef BOARD_H750_H
#define BOARD_H750_H

#include "scan_controller.h"

void board_early_safe_pins(void);
void board_sos_irq(void);
void board_at_speed_irq(void);
void board_supervisor_irq(void);
void board_line_move_irq(void);
bool board_init(scan_controller_t *scan);
scan_port_t board_scan_port(void);
uint32_t board_now_us(void);
bool board_at_speed(void);
uint32_t board_lock(void);
void board_unlock(uint32_t saved_primask);
bool board_reference_only(bool enable);
void board_watchdog_refresh(void);
void board_emergency_off(void);

void board_fast_stop_isr(bool gecko);
#endif
