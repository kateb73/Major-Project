#ifndef TALKTOBOARDS_H
#define TALKTOBOARDS_H

#include "stm32f3xx_hal.h"


void age_check_comm_init(void);
void set_age_check_signal(uint8_t state);
void EXTI3_IRQHandler(void);

#endif /* TALKTOBOARDS_H */
