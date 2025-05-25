#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>

// Initialize GPIO for feedback LED
void Display_Init(void);

// Update feedback LED state
void Display_UpdateLedFlashing(int is_beam_detected, int age_check);

#endif
