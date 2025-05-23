#include <stdlib.h>
#include <math.h>
#include "main.h"
#include "timer.h"
#include "stm32f3xx_hal.h"
#include "pokies.h"
#include "gpio.h"

extern TIM_HandleTypeDef htim2; //tim2 definition for pwm for motor

//variables
volatile int pokies_interrupt_flag = 0;  //flag for interrupt to be checked in while loop
volatile int drinks_interrupt_flag = 0;  //flag for interrupt to be checked in while loop
volatile int last_pokies_interrupt_time = 0;  //used for debouncing button press
volatile int last_drinks_interrupt_time = 0;  //used for debouncing button press

void (*EXTI4_Callback)(void) = 0;
void (*EXTI5_Callback)(void) = 0;

//set callback for EXTI4 interrupt
void EXTI4_RegisterCallback(void (*callback)(void)) {
    EXTI4_Callback = callback;
}

//set callback for EXTI5 interrupt
void EXTI5_RegisterCallback(void (*callback)(void)) {
    EXTI5_Callback = callback;
}

void pokiesButtonHandler(void) {
    int current_time = HAL_GetTick();
    if (current_time - last_pokies_interrupt_time > 200)  // debounce 200ms
    {
      pokies_interrupt_flag = 1; //set flag
      last_pokies_interrupt_time = current_time;
    }
}

void drinksButtonHandler(void) {
    int current_time = HAL_GetTick();
    if (current_time - last_drinks_interrupt_time > 200)  // debounce 200ms
    {
      drinks_interrupt_flag = 1; //set flag
      last_drinks_interrupt_time = current_time;
    }
}

void EXTI4_IRQHandler(void) {
    if (EXTI->PR & EXTI_PR_PR4) {
        EXTI->PR |= EXTI_PR_PR4;  // Clear the interrupt pending bit

        if (EXTI4_Callback) {
            EXTI4_Callback();  // Call the user-defined callback
        }
    }
}

void EXTI9_5_IRQHandler(void) {
    if (EXTI->PR & EXTI_PR_PR5) {
        EXTI->PR |= EXTI_PR_PR5;  // Clear the interrupt pending bit

        if (EXTI5_Callback) {
            EXTI5_Callback();  // Call the user-defined callback
        }
    }
}

//initialise PC1,2,3,4,5
void initialiseGPIO(void) {
    RCC->AHBENR |= RCC_AHBENR_GPIOCEN;    // Enable GPIOC clock

    // Clear mode bits for PC0, PC1, PC2, and PC3
    GPIOC->MODER &= ~((0x3 << (0 * 2)) | (0x3 << (1 * 2)) | (0x3 << (2 * 2)) | (0x3 << (3 * 2)));

    // Set PC0, PC1, PC2, and PC3 to output mode (01)
    GPIOC->MODER |=  ((0x1 << (0 * 2)) | (0x1 << (1 * 2)) | (0x1 << (2 * 2)) | (0x1 << (3 * 2)));

    GPIOC->OSPEEDR |= ((0x3 << 0)  |  // PC0
    				   (0x3 << 2)   |  // PC1
                       (0x3 << 4)   |  // PC2
                       (0x3 << 6)   |  // PC3
                       (0x3 << 8)   |  // PC4
                       (0x3 << 10)  |  // PC5
                       (0x3 << 12)  |  // PC6
                       (0x3 << 14));   // PC7
                       // High speed

    // Set PC4, PC5, PC6, and PC7 to input mode
    GPIOC->MODER &= ~((0x3 << (4 * 2)) | (0x3 << (5 * 2)) | (0x3 << (6 * 2)) | (0x3 << (7 * 2)));



    __disable_irq();  // Disable interrupts during config

    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;  // Enable SYSCFG clock

    // Map EXTI4 to PC4
    SYSCFG->EXTICR[1] &= ~(0xF << 0);
    SYSCFG->EXTICR[1] |= SYSCFG_EXTICR2_EXTI4_PC;

    // Map EXTI5 to PC1
    SYSCFG->EXTICR[1] &= ~(0xF << 4);
    SYSCFG->EXTICR[1] |= SYSCFG_EXTICR2_EXTI5_PC;

    // Configure EXTI4 and EXTI5
    EXTI->RTSR |= EXTI_RTSR_TR4 | EXTI_RTSR_TR5; // Rising edge
    EXTI->IMR  |= EXTI_IMR_MR4 | EXTI_IMR_MR5;   // Unmask

    NVIC_SetPriority(EXTI4_IRQn, 1);      // EXTI4 priority
    NVIC_EnableIRQ(EXTI4_IRQn);          // Enable EXTI4

    NVIC_SetPriority(EXTI9_5_IRQn, 2);    // EXTI5 shared handler
    NVIC_EnableIRQ(EXTI9_5_IRQn);        // Enable EXTI5

    __enable_irq();  // Re-enable global interrupts

    EXTI4_RegisterCallback(pokiesButtonHandler);
    EXTI5_RegisterCallback(drinksButtonHandler);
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
	Custom_Delay(680);
	HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_1);
}

void runWinner(void) {
	Custom_Delay(500);
	//open chest
	TIM2->CCR1 = 200;
	HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
	Custom_Delay(680);
	HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_1);
	//infinite loop of flashing LEDs
	while(1){
	  shiftOut3Bytes(0xAA,0xAA,0xAA);
	  Custom_Delay(600);
	  shiftOut3Bytes(0x55,0x55,0x55);
	  Custom_Delay(600);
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

        Custom_Delay(generateDelay(delayTimes[step])); //delay for the current delay time
    }

    if (successOrFail == 2) {
    	return 1; //if winner
    } else {
    	return 0; //if loser
    }
}
