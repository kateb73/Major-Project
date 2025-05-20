#ifndef POKIES_HEADER
#define POKIES_HEADER

#include <stdint.h>

//variables
extern volatile int pokies_interrupt_flag; //flag for interrupt to be checked in while loop
extern volatile int last_pokies_interrupt_time; //used for debouncing button press
extern volatile int drinks_interrupt_flag; //flag for interrupt to be checked in while loop
extern volatile int last_drinks_interrupt_time; //used for debouncing button press

//run pokies
int runPokies(int successOrFail);

//once they have won
void runWinner(void);

//initialise chest and leds
void initialiseChestAndLeds (void);

//initilise GPIO for PC1,2,3,4,5,6,7
void initialiseGPIO(void);

#endif
