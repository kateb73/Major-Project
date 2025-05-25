#include "stm32f303xc.h"
#include "initialise.h"

volatile uint8_t transmitting = 0;
volatile uint8_t age_check = 0;
volatile uint8_t last_age = 0;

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
	ADC1->SQR1 |= 0x02 << ADC_SQR1_SQ1_Pos; 	// request channel 2 (corresponds to PA1)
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


void enable_interrupt() {
	// Disable the interrupts while messing around with the settings
	//  otherwise can lead to strange behaviour
	__disable_irq();

	// Enable the system configuration controller (SYSCFG in RCC)
	RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;

	// External Interrupts details on large manual page 294)
	// PA0 is on interrupt EXTI0 large manual - page 250
	// EXTI0 in  SYSCFG_EXTICR1 needs to be 0x00 (SYSCFG_EXTICR1_EXTI0_PA)
	SYSCFG->EXTICR[0] = SYSCFG_EXTICR1_EXTI0_PA;

	//  Select EXTI0 interrupt on rising edge
	EXTI->RTSR |= EXTI_RTSR_TR0; // rising edge of EXTI line 0 (includes PA0)

	// set the interrupt from EXTI line 0 as 'not masked' - as in, enable it.
	EXTI->IMR |= EXTI_IMR_MR0;

	// Tell the NVIC module that EXTI0 interrupts should be handled
	NVIC_SetPriority(EXTI0_IRQn, 1);  // Set Priority
	NVIC_EnableIRQ(EXTI0_IRQn);

	// Re-enable all interrupts (now that we are finished)
	__enable_irq();
}

void EXTI0_IRQHandler(void) {
    // Clear pending interrupt flag
    EXTI->PR |= EXTI_PR_PR0;

    if ((transmitting == 0) && age_check == 0) {
        transmitting = 1;  // start transmitting
    }

    else {
        transmitting = 0;  // stop transmitting

        if (last_age >= 18) {
        	age_check = 1;
        }
    }
}


void timer_init(void) {
    // Enable TIM2 clock
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    // Set prescaler to get 1 MHz timer tick period (1 tick every µs)
    TIM2->PSC = 48 - 1;

    // ensure timer turned off
    TIM2->CR1 &= ~TIM_CR1_CEN;
}

void delay_ms(uint32_t ms) {
    // Set auto-reload value
    TIM2->ARR = ms * 1000 - 1;

    // clear counter
    TIM2->CNT = 0;

    // turn timer on
    TIM2->CR1 |= TIM_CR1_CEN;

    // wait for update event
    while (!(TIM2->SR & TIM_SR_UIF)) {}

    // Clear update flag
    TIM2->SR &= ~TIM_SR_UIF;

    // Stop timer
    TIM2->CR1 &= ~TIM_CR1_CEN;
}

void breakbeam_gpio_init(void) {
    // Enable GPIOA clock
    RCC->AHBENR |= RCC_AHBENR_GPIOAEN | RCC_AHBENR_GPIOCEN;

    // Configure PA2 as input with pull-up
    GPIOA->MODER &= ~GPIO_MODER_MODER2; // Input mode (00)
    GPIOA->PUPDR &= ~GPIO_PUPDR_PUPDR2; // reset PUPDR (00)
    GPIOA->PUPDR |= GPIO_PUPDR_PUPDR2_0; // Pull-up (01)

    // Configure PA3 as output (red LED)
	GPIOA->MODER &= ~GPIO_MODER_MODER3;
	GPIOA->MODER |= GPIO_MODER_MODER3_0; // Output mode (01)
	GPIOA->OTYPER &= ~GPIO_OTYPER_OT_3;  // Push-pull (00)
	//GPIOA->OSPEEDR &= ~GPIO_OSPEEDER_OSPEEDR3; // Clear speed
	//GPIOA->OSPEEDR |= GPIO_OSPEEDER_OSPEEDR3_0; // Medium speed (01)
}
