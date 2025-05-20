#include <stdlib.h>
#include <math.h>
#include "main.h"
#include "stm32f3xx_hal.h"
#include "pokies.h"

extern TIM_HandleTypeDef htim2; //tim2 definition for pwm for motor

//variables
volatile int pokies_interrupt_flag = 0;  //flag for interrupt to be checked in while loop
volatile int last_pokies_interrupt_time = 0;  //used for debouncing button press

void (*EXTI0_Callback)(void) = 0;

//set callback for EXTI0 interrupt
void EXTI0_RegisterCallback(void (*callback)(void)) {
    EXTI0_Callback = callback;
}

void pushButtonHandler(void) {
    int current_time = HAL_GetTick();
    if (current_time - last_pokies_interrupt_time > 200)  // debounce 200ms
    {
      pokies_interrupt_flag = 1; //set flag
      last_pokies_interrupt_time = current_time;
    }
}

void EXTI0_IRQHandler(void) {
    if (EXTI->PR & EXTI_PR_PR0) {
        EXTI->PR |= EXTI_PR_PR0;  // Clear the interrupt pending bit

        if (EXTI0_Callback) {
            EXTI0_Callback();  // Call the user-defined callback
        }
    }
}

//initialise PC0,1,2,3
void initialiseGPIO(void) {
	RCC->AHBENR |= RCC_AHBENR_GPIOCEN;    //activating GPIOC clock
	// Set output mode (01) for PC1, PC2, PC3
	GPIOC->MODER |=  ((0x1 << 2) | (0x1 << 4) | (0x1 << 6));
	// Set high speed (11) for PC0, PC1, PC2, PC3
	GPIOC->OSPEEDR |=  ((0x3 << 0) | (0x3 << 2) | (0x3 << 4) | (0x3 << 6));

	__disable_irq();  // Temporarily disable global interrupts for safe setup

	RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;  // Enable clock for System Configuration Controller

	SYSCFG->EXTICR[0] = SYSCFG_EXTICR1_EXTI0_PC;  // Set EXTI0 mode to GPIOC pin 0 (PC0)

	EXTI->RTSR |= EXTI_RTSR_TR0;  // Enable rising edge trigger for EXTI0
	EXTI->IMR  |= EXTI_IMR_MR0;   // Enable EXTI0 line

	NVIC_SetPriority(EXTI0_IRQn, 1);  // Set interrupt priority (1 is medium-high)
	NVIC_EnableIRQ(EXTI0_IRQn);      // Enable EXTI0 interrupt in the NVIC

	__enable_irq();  // Re-enable global interrupts

	EXTI0_RegisterCallback(pushButtonHandler);
}

// Write a pin value on GPIOC (pinNumber: 0-15, value: 0 or 1)
void GPIOC_WritePin(uint8_t pinNumber, uint8_t value) {
    if (value) {
        GPIOC->BSRR = (1 << pinNumber);       // Set pin high
    } else {
        GPIOC->BSRR = (1 << (pinNumber + 16)); // Set pin low (reset)
    }
}

// Pulse pin on GPIOC: set high then immediately low
void pulsePin(uint8_t pinNumber) {
    GPIOC_WritePin(pinNumber, 1);  // Set pin high
    GPIOC_WritePin(pinNumber, 0);  // Set pin low
}

void shiftOut3Bytes(uint8_t byte1, uint8_t byte2, uint8_t byte3)
{
    // Send MSB first: byte1 will end up in the last 595
    for (int i = 7; i >= 0; i--) {
        GPIOC_WritePin(1, (byte1 & (1 << i)) ? 1 : 0);
        pulsePin(2);
    }

    // Send middle byte
    for (int i = 7; i >= 0; i--) {
        GPIOC_WritePin(1, (byte2 & (1 << i)) ? 1 : 0);
        pulsePin(2);
    }

    // Send last byte
    for (int i = 7; i >= 0; i--) {
        GPIOC_WritePin(1, (byte3 & (1 << i)) ? 1 : 0);
        pulsePin(2);
    }

    // Pulse latch after all 24 bits are shifted
    pulsePin(3);
}

//initialise
void initialiseChestAndLeds (void) {
	//no Leds on
	shiftOut3Bytes(0,0,0);
	//get chest servo to 0 as initial position
	TIM2->CCR1 = 50;
	HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
	HAL_Delay(680);
	HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_1);
}

void runWinner(void) {
	HAL_Delay(500);
	//open chest
	TIM2->CCR1 = 200;
	HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
	HAL_Delay(680);
	HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_1);
	//infinite loop of flashing LEDs
	while(1){
	  shiftOut3Bytes(0xAA,0xAA,0xAA);
	  HAL_Delay(600);
	  shiftOut3Bytes(0x55,0x55,0x55);
	  HAL_Delay(600);
	 }
}

//generate delay times between Led changes
void generateDelayTimes(uint16_t *delayTimes, uint16_t steps) {
    for (uint16_t i = 0; i < steps; i++) {
        delayTimes[i] = ((uint32_t)5000 * i) / (steps - 1);
    }
}

//generate delays between Leds
int generateDelay(int delay) {
	return (int)1.0/500000000.0*pow(delay, 3) + 60; //function determined to give aesthetic times
}

//run pokies
int runPokies(int successOrFail) {
    uint8_t ledPattern[6] = { //led patterns
        0b00000010,
        0b00000100,
        0b00001000,
        0b00010000,
        0b00100000,
        0b01000000
    };

    int steps = 60 + rand() % 11; //random number of steps from 60 to 70

    uint16_t delayTimes[steps];
    generateDelayTimes(delayTimes, steps); //generate delays

    //random starting LED for all 3 lines
    int currentLED1 = rand() % 6;
    int currentLED2 = rand() % 6;
    int currentLED3 = rand() % 6;

    //if it cannot win
    if (successOrFail == 0) {
        // If all three values are the same, pick two at random to make different
        if (currentLED1 == currentLED2 && currentLED2 == currentLED3) {
            int pairToBreak = rand() % 3; // 0: break 1&2, 1: break 2&3, 2: break 1&3

            if (pairToBreak == 0) {
                // Make currentLED2 different from currentLED1
                do {
                    currentLED2 = rand() % 6;
                } while (currentLED2 == currentLED1);
            } else if (pairToBreak == 1) {
                // Make currentLED3 different from currentLED2
                do {
                    currentLED3 = rand() % 6;
                } while (currentLED3 == currentLED2);
            } else {
                // Make currentLED3 different from currentLED1
                do {
                    currentLED3 = rand() % 6;
                } while (currentLED3 == currentLED1);
            }
        }
    }  else {
        // successOrFail == 1, can win
        int chance = rand() % 3; // 0, 1, or 2 so 1 in 3 chance

        if (chance == 0) {
            // Make all three the same
            currentLED2 = currentLED1;
            currentLED3 = currentLED1;
            successOrFail = 2; //winner !
        } else {
            // Make sure not all three are the same
            while (currentLED1 == currentLED2 && currentLED2 == currentLED3) {
                currentLED2 = rand() % 6;
                currentLED3 = rand() % 6;
            }
        }
    }

    for (int step = 0; step < steps; step++) {
        // Output current LED pattern
        shiftOut3Bytes(ledPattern[currentLED1],ledPattern[currentLED2],ledPattern[currentLED3]);

        // Increment and wrap around with modulus
        currentLED1 = (currentLED1 + 1) % 6;
        currentLED2 = (currentLED2 + 1) % 6;
        currentLED3 = (currentLED3 + 1) % 6;

        HAL_Delay(generateDelay(delayTimes[step])); //delay for the current delay time
    }

    if (successOrFail == 2) {
    	return 1; //if winner
    } else {
    	return 0; //if loser
    }
}
