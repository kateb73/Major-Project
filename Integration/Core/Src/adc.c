#include "stm32f303xc.h"
#include "adc.h"
#include "serial.h"
#include "timer.h"
#include "for_drinks.h"

/* ADC variables */
volatile uint16_t adc_value = 0;    // shared storage for the latest sample
volatile uint8_t scale = 0;
uint8_t *led_register = ((uint8_t*)&(GPIOE->ODR)) + 1;  // get a pointer to the location of the LEDs

/* LDR state variables */
static volatile uint8_t ldr_reset_required = 0;    // Flag indicating a reset is required
static uint32_t last_ldr_check_time = 0;           // For debouncing LDR readings
static uint16_t ldr_threshold = 1000;              // Threshold for detecting covered LDR (adjust as needed)


// —————— ADC setup for single-shot + EOS interrupt ——————
void ADC_enable_single(void) {
    // enable the clock for ADC1
    RCC->AHBENR   |= RCC_AHBENR_ADC12EN;
    // set to synchronise the ADC with the clock
    ADC12_COMMON->CCR |= ADC12_CCR_CKMODE_0;
    // PA2 analog mode (ADC_IN2), using U to denote an unsigned integer
    GPIOA->MODER |= (3U << (2 * 2));
    // ADEN must be = 0 for configuration (is the default)
    ADC1->CR &= ~ADC_CR_ADVREGEN; // clear voltage regulator enable
    ADC1->CR |= ADC_CR_ADVREGEN_0; // set ADVREGEN TO 01
    ADC1->CR &= ~ADC_CR_ADCALDIF; // clear bit to enable Single-ended-input
    // calibrate the ADC (self calibration routine)
    ADC1->CR |= ADC_CR_ADCAL;
    while((ADC1->CR & ADC_CR_ADCAL) == ADC_CR_ADCAL); // Waiting for the calibration to finish
    // select the channel, only one conversion so it goes in
    ADC1->SQR1 = 0;
    ADC1->SQR1 |= 0x03 << ADC_SQR1_SQ2_Pos; // set the request for channel 3, connected to PA2
    ADC1->SQR1 |= 0x00 << ADC_SQR1_L_Pos; // set the number of channels to read, 1 so L=0
    ADC1->CFGR &= ~ADC_CFGR_CONT;            // single-shot mode
    // Setting up EOS (when sequence has finished conversion) interrupt
    ADC1->IER |= ADC_IER_EOSIE;
    NVIC_SetPriority(ADC1_2_IRQn, 1);
    NVIC_EnableIRQ(ADC1_2_IRQn);
    // Enable the ADC
    ADC1->CR |= ADC_CR_ADEN;
    // Wait for the ADC to be ready.
    while (ADC1->ISR == 0);
}

// —————— Timer2 setup for 1 kHz update ——————
void TIM2_init(void) {
    // assume 72 MHz APB1 timer clock
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN_Msk;
    TIM2->PSC = 4800  - 1;  // 48 MHz/4800 = 10 kHz
    TIM2->ARR = 10    - 1;  // 10 kHz/10 = 1 kHz
    TIM2->CR1  |= TIM_CR1_CEN;  // start timer
}

// —————— Enable Timer2 interrupts ——————
void enableInterrupts()
{
    __disable_irq();
    // Request an interrupt upon successful output compare
    TIM2->DIER |= TIM_DIER_UIE;
    // Set priority and enable interrupts
    NVIC_SetPriority(TIM2_IRQn, 2);
    NVIC_EnableIRQ(TIM2_IRQn);
    __enable_irq();
}

// —————— Timer2 IRQ: start one ADC conversion ——————
void TIM2_IRQHandler(void) {
    if (TIM2->SR & TIM_SR_UIF) {
        TIM2->SR &= ~TIM_SR_UIF;         // clear interrupt flag, TIM_SR_UIF: SR = TIM stat register, UIF = Update Interrupt Flag bit
        ADC1->CR |= ADC_CR_ADSTART;      // trigger a single ADC conversion to occur
    }
}

// —————— ADC IRQ: read result, clear EOS ——————
void ADC1_2_IRQHandler(void) {
    if (ADC1->ISR & ADC_ISR_EOS) {
        adc_value = ADC1->DR;            // read DR clears EOC
        ADC1->ISR |= ADC_ISR_EOS;        // clear EOS
        // now adc_value holds your 12-bit sample
    }
}

/**
 * @brief  Initialize LDR module
 * @retval None
 */
void LDR_Init(void)
{
    // Initialize state variables
    ldr_reset_required = 0;
    last_ldr_check_time = 0;

}

/**
 * @brief  Check if a level reset is required (LDR was covered)
 * @retval 1 if reset is required, 0 otherwise
 */
uint8_t LDR_IsResetRequired(void)
{
    return ldr_reset_required;
}

/**
 * @brief  Clear the reset flag after handling reset
 * @retval None
 */
void LDR_ClearResetFlag(void)
{
    ldr_reset_required = 0;
}

/**
 * @brief  Update LDR state based on ADC readings
 * @details This should be called regularly in the main loop
 * @retval None
 */
void LDR_Update(void)
{
    uint32_t current_time = Custom_GetTick();

    // Only check every 200ms to avoid false triggers
    if (Custom_ElapsedTicks(last_ldr_check_time) >= 200)
    {
        last_ldr_check_time = current_time;

        // Check if LDR is covered (low light = high resistance = low ADC value)
        if (adc_value < ldr_threshold && !ldr_reset_required && Timer_UpdateMovementStatus())
        {
            // LDR is covered and movement is active, trigger reset
            ldr_reset_required = 1;

            // Stop current movement
            Timer_StopMovement();

            // Send reset command to other board
            BoardComm_SendCommand(2);

        }
    }
}
