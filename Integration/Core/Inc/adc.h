#ifndef ADC_H
#define ADC_H

#include "stm32f303xc.h"

/* ADC function prototypes */
void ADC_enable_single(void);
void TIM2_init(void);
void enableInterrupts(void);

/* LDR function prototypes */
void LDR_Init(void);
uint8_t LDR_IsResetRequired(void);
void LDR_ClearResetFlag(void);
void LDR_Update(void);

#endif /* ADC_H */
