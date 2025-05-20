#include "stm32f303xc.h"
#include "ADC.h"
#include "Serial.h"

// define ADC value variables
uint8_t adc_value = 0;
uint8_t scale = 0;
// get a pointer to the location of the LEDs
uint8_t *led_register = ((uint8_t*)&(GPIOE->ODR)) + 1;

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

	// Calibrate ADC
	ADC1->CR &= ~ADC_CR_ADCALDIF;							// set ADCALDIF=0 for single-ended input mode
	ADC1->CR |= ADC_CR_ADCAL;
	while ((ADC1->CR & ADC_CR_ADCAL) == ADC_CR_ADCAL);		// wait until ADCAL=0


	ADC1->SQR1 = 0; 							// clear existing channel requests
	ADC1->SQR1 |= 0x02 << ADC_SQR1_SQ1_Pos; 	// set the request for channel 2 (corresponds to cPA2
	ADC1->SQR1 |= 0x00 << ADC_SQR1_L_Pos; 		// sequence length = 1 conversion

	// Activate continuous mode
	ADC1->CFGR |= ADC_CFGR_CONT;

	// Turn on ADC
	ADC1->CR |= ADC_CR_ADEN;
	while (!(ADC1->ISR & ADC_ISR_ADRDY));  		// wait until ADRDY = 1

	// request the process to start
	ADC1->CR |= ADC_CR_ADSTART;
}

//uint16_t ADC_read(void) {
//	while (!(ADC1->ISR & ADC_ISR_EOC)) {}
//	return (uint16_t) ADC1->DR;           // Return 12-bit result
//}

// ADC1 and ADC2 share one IRQ vector on F3
void ADC1_2_IRQHandler(void) {

//    // Check for end‐of‐sequence flag
//    if (ADC1->ISR & ADC_ISR_EOS) {
//        // Read the data
//        adc_value = ADC_read();
//        SerialOutputString((uint8_t*)adc_value, &USART1_PORT);
//
//        // Clear the EOS flag by writing 1
//        ADC1->ISR |= ADC_ISR_EOS;
//
//        // (Optional) Do something with adc_value here,
//        // e.g. light LEDs based on its range.
//    }

    // Wait for the end of conversion
	while(!(ADC1->ISR &= ADC_ISR_EOC));

	adc_value = ADC1->DR;

	// read the value from ADC1->DR,
	// full range is 12 bits (0xFFF maximum)
	// divide the scale into 8 even partitions (for 8 leds)
	scale = adc_value / (0xfff / 8);

	if (scale > 7) {
		scale = 7;
	}

	*led_register = 1 << scale ;

}

void ADC_interrupt_init(void) {
    // 1) Enable the ADC end-of-sequence interrupt
    ADC1->IER |= ADC_IER_EOSIE;

    // 2) Tell the NVIC about it
    NVIC_SetPriority(ADC1_2_IRQn, 1);
    NVIC_EnableIRQ(ADC1_2_IRQn);
}
