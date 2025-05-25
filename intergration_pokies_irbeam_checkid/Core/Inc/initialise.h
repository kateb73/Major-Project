#ifndef INITIALISE_H
#define INITIALISE_H

extern volatile uint8_t transmitting;
extern volatile uint8_t age_check;
extern volatile uint8_t last_age;

void enable_clocks();
void enable_interrupt();
void initialise_board();
void ADC_enable();
uint16_t ADC_read(void);

#endif
