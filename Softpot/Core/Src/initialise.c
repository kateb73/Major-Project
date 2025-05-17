#include "stm32f303xc.h"
#include "initialise.h"

// enable the clocks for desired peripherals (GPIOA, C and E)
void enable_clocks() {
	RCC->AHBENR |= RCC_AHBENR_GPIOAEN | RCC_AHBENR_GPIOCEN | RCC_AHBENR_GPIOEEN;
}

// initialise the discovery board I/O (just outputs: inputs are selected by default)
void initialise_board() {

	// get a pointer to the second half word of the MODER register (for outputs pe8-15)
	uint16_t *led_output_registers = ((uint16_t *)&(GPIOE->MODER)) + 1;
	*led_output_registers = 0x5555;
}

void ADC_enable() {
	// Enable ADC clock
	RCC->AHBENR |= RCC_AHBENR_ADC12EN;

	ADC12_COMMON->CCR |= ADC12_CCR_CKMODE_0;

	// Enable ADC internal voltage regulator (ADCREG)
	ADC1->CR &= ~ADC_CR_ADVREGEN;        		// Set to 00 (reset)
	ADC1->CR |= ADC_CR_ADVREGEN_0;       		// Set to 01 (enabled)
	// for (volatile int i = 0; i < 1000; i++); 	// wait for startup time TADCVREG_STUP = 10 us for ADC voltage regulator

	// Calibrate ADC
	ADC1->CR &= ~ADC_CR_ADCALDIF;							// set ADCALDIF=0 for single-ended input mode
	ADC1->CR |= ADC_CR_ADCAL;
	while ((ADC1->CR & ADC_CR_ADCAL) == ADC_CR_ADCAL);		// wait until ADCAL=0


	ADC1->SQR1 = 0; 							// clear existing channel requests
	ADC1->SQR1 |= 0x01 << ADC_SQR1_SQ1_Pos; 	// request channel 1
	ADC1->SQR1 |= 0x00 << ADC_SQR1_L_Pos; 		// sequence length = 1 conversion

	// Activate continuous mode
	ADC1->CFGR |= ADC_CFGR_CONT;

	// Turn on ADC
	ADC1->CR |= ADC_CR_ADEN;
	while (!(ADC1->ISR & ADC_ISR_ADRDY));  		// wait until ADRDY = 1

	// request the process to start
	ADC1->CR |= ADC_CR_ADSTART;
}

uint16_t ADC_read(void) {
    while (!(ADC1->ISR & ADC_ISR_EOC));   // Wait for end of conversion
    return (uint16_t) ADC1->DR;           // Return 12-bit result
}

