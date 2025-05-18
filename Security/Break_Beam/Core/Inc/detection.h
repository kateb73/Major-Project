#ifndef DETECTION_H_
#define DETECTION_H_

#include "main.h"

// Initialize the detection module (IR LED and receiver)
void Detection_Init(void);

// Turn on/off the IR LED
void Detection_SetIRLedState(GPIO_PinState state);

// Read the receiver's signal
GPIO_PinState Detection_GetBeamStatus(void);

// Check if the beam is detected (returns 1 if detected, 0 if broken)
int Detection_IsBeamDetected(void);

#endif /* DETECTION_H_ */
