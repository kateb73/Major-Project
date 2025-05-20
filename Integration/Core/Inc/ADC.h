// main.h
#ifndef MAIN_H
#define MAIN_H

#include <stdint.h>
#include "stm32f303xc.h"
#include "serial.h"

//void enable_clocks();
void initialise_board();
uint16_t ReadADC(uint32_t channel);
void ContinuousReadSingleChannelADC();
void SingleReadMultiChannelADC();

#endif // main.h
