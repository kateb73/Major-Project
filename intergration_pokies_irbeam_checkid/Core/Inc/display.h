#ifndef DISPLAY_H_
#define DISPLAY_H_

#include "main.h"

// Initialize the display module (feedback LED)
void Display_Init(void);

// Update feedback LED: OFF if beam detected, flashing if broken
void Display_UpdateLedFlashing(int is_beam_detected, int flash_state);

#endif /* DISPLAY_H_ */
