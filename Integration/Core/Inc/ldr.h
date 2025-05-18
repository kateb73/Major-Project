/**
  * @file    ldr.h
  * @brief   Light Dependent Resistor (LDR) module for level reset detection
  */

#ifndef LDR_H
#define LDR_H

#include "stm32f303xc.h"

/* Function prototypes */
void LDR_Init(void);
void LDR_CheckValue(void);
uint8_t LDR_IsResetRequired(void);
void LDR_ClearResetFlag(void);
uint16_t LDR_GetRawValue(void);

#endif /* LDR_H */
