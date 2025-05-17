#ifndef POKIES_HEADER
#define POKIES_HEADER

#include <stdint.h>

//variables
extern volatile int pokies_interrupt_flag; //flag for interrupt to be checked in while loop
extern volatile int last_pokies_interrupt_time; //used for debouncing button press

//shift out 3 bytes to LEDs
void shiftOut3Bytes(uint8_t byte1, uint8_t byte2, uint8_t byte3);

//run pokies
int runPokies(int successOrFail);

//once they have won
void runWinner(void);

//initialise chest and leds
void initialiseChestAndLeds (void);

#endif
