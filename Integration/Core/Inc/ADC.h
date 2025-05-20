#ifndef ADC_H
#define ADC_H

void ADC_enable_single(void);
void TIM2_init(void);
void enableInterrupts();
void TIM2_IRQHandler(void);
void ADC1_2_IRQHandler(void);

#endif
