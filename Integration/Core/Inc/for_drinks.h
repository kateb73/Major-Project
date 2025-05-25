#ifndef FOR_DRINKS_H
#define FOR_DRINKS_H

#include "stm32f3xx_hal.h"


void age_check_comm_init(void);
void set_age_check_signal(uint8_t state);
void EXTI3_IRQHandler(void);

void age_check_comm_init(void);
void send_message_to_other_board(uint8_t message);

#endif /* TALKTOBOARDS_H */
