#ifndef __TALK_TO_BOARD_H
#define __TALK_TO_BOARD_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>


uint8_t IsSystemEnabled(void);

void send_message(uint8_t message_type);

void send_message_init(void);

void pokies_flag(void);


#ifdef __cplusplus
}
#endif

#endif /* __TALK_TO_BOARD_H */
