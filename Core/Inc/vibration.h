#ifndef VIBRATION_H
#define VIBRATION_H

#include "main.h"
#include <stdint.h>

void         Vibration_Init(void);
uint32_t     Vibration_Check(void);
const char  *Vibration_GetStatus(uint32_t count);

#endif /* VIBRATION_H */
