#ifndef FIRMWARE_APP_H
#define FIRMWARE_APP_H
#include <stdbool.h>
#include "scan_controller.h"
bool Firmware_Init(void);
bool Firmware_Command(const char *line);
bool Firmware_GeckoActive(void);
bool Firmware_StopPending(void);
void Firmware_RequestStopISR(void);
void Firmware_RxFaultISR(void);
/* Called with board IRQ serialization held; performs no UART transmission. */
void Firmware_ServiceRequests(void);
void Firmware_Poll(void);
scan_controller_t *Firmware_Controller(void);
#endif
