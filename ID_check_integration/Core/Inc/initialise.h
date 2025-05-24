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
void EXTI0_IRQHandler(void);
void timer_init(void);
void delay_ms(uint32_t ms);
void breakbeam_gpio_init(void);

#endif
