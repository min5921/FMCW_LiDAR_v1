#ifndef TRIGGER_PA9_H
#define TRIGGER_PA9_H

#include <stdbool.h>

bool TriggerPA9_Init(void);
bool TriggerPA9_Prepare(void);
bool TriggerPA9_Complete(void);
void TriggerPA9_Cancel(void);

#endif
