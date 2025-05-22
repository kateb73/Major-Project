#ifndef TIMER_H
#define TIMER_H
#include "main.h"
void Timer_Init(uint32_t interval_ms, void (*callback)(void));
void Timer_Start(void);
void Timer_Stop(void);
#endif /* TIMER_H */
