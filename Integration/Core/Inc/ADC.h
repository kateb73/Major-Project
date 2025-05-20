#ifndef ADC_H
#define ADC_H


void enable_clocks();
void initialise_board();
void ADC_enable();
void ADC1_2_IRQHandler(void);
void ADC_interrupt_init(void);
//uint16_t ADC_read(void);

#endif
