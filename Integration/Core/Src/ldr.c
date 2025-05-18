/**
  * @file    ldr.c
  * @brief   Light Dependent Resistor (LDR) module for level reset detection
  *
  * Hardware: 5V → LDR → 9.6kΩ → Ground
  * ADC connected at the junction between LDR and resistor
  */

#include "ldr.h"
#include "timer.h"

/* Define threshold values for LDR */
#define LDR_THRESHOLD_RESET   2000    // Will be adjusted during calibration
#define RESET_LED_PIN         10      // Red LED (LD5) on PE10
#define STARTUP_DELAY_MS      5000    // 5 second startup delay
#define POST_CALIB_DELAY_MS   3000    // 3 second pause after calibration
#define HYSTERESIS_MARGIN     10      // Margin to prevent oscillation

/* Global variables */
static uint8_t level_reset_required = 0;
static uint16_t ldr_threshold = 2000;  // Dynamic threshold adjusted during calibration
static uint16_t uncovered_value = 0;   // Value when uncovered
static uint16_t covered_value = 0;     // Value when covered
static uint8_t startup_phase = 1;      // Start in startup phase
static uint8_t calibration_mode = 0;   // Calibration mode flag
static uint8_t post_calib_phase = 0;   // Post-calibration pause phase
static uint32_t startup_time = 0;      // Startup timer
static uint32_t post_calib_time = 0;   // Post-calibration pause timer
extern USART_TypeDef* USART1_PORT;

/* Private function prototypes */
static void LDR_EnableClocks(void);
static void LDR_InitializeBoardIO(void);
static void LDR_EnableADC(void);
static uint16_t LDR_ReadADC(void);
static void LDR_CalibrateThreshold(void);
static void LDR_HandleStartupPhase(void);
static void LDR_HandlePostCalibrationPhase(void);

/**
 * @brief Initialize the ADC and GPIO for LDR functionality
 */
void LDR_Init(void) {
    /* Initialize clocks */
    LDR_EnableClocks();

    /* Configure PA0 as analog input (for ADC channel 1) */
    GPIOA->MODER |= GPIO_MODER_MODER0;  // Set PA0 to analog mode (11)

    /* Initialize board IO */
    LDR_InitializeBoardIO();

    /* Initialize ADC */
    LDR_EnableADC();

    /* Reset level reset flag */
    level_reset_required = 0;

    /* Initialize startup phase */
    startup_phase = 1;
    startup_time = Custom_GetTick();

    /* Set calibration mode (will run after startup phase) */
    calibration_mode = 0;
    post_calib_phase = 0;

    /* Initial debug message */
    uint8_t startup_msg[100];
    sprintf((char*)startup_msg, "LDR module initialized - Circuit: 5V-LDR-9.6kΩ-GND\r\n"
           "Waiting %d seconds before starting...\r\n", STARTUP_DELAY_MS/1000);
    SerialOutputString(startup_msg, &USART1_PORT);
}

/**
 * @brief Get the raw ADC value from the LDR
 * @return 12-bit ADC reading
 */
uint16_t LDR_GetRawValue(void) {
    return LDR_ReadADC();
}

/**
 * @brief Handle the startup delay phase
 */
static void LDR_HandleStartupPhase(void) {
    uint32_t elapsed = Custom_ElapsedTicks(startup_time);
    uint32_t remaining = (elapsed >= STARTUP_DELAY_MS) ? 0 : (STARTUP_DELAY_MS - elapsed);

    /* Display countdown every second */
    if ((Custom_GetTick() % 1000) == 0 && remaining > 0) {
        uint8_t msg[100];
        sprintf((char*)msg, "Starting in %d seconds...\r\n", (remaining / 1000) + 1);
        SerialOutputString(msg, &USART1_PORT);

        /* Flash LEDs in sequence during countdown */
        uint8_t led_index = (Custom_GetTick() / 1000) % 8;
        GPIOE->BSRR = 0xFF << 16;  // Reset all LEDs
        GPIOE->BSRR = (1 << (8 + led_index));  // Light up next LED
    }

    /* Check if startup delay is complete */
    if (elapsed >= STARTUP_DELAY_MS) {
        startup_phase = 0;  // End startup phase

        /* Turn off all LEDs */
        GPIOE->BSRR = 0xFF << 16;  // Reset all LEDs

        /* Start calibration */
        calibration_mode = 1;

        /* Announce calibration phase */
        uint8_t msg[100];
        sprintf((char*)msg, "Startup delay complete!\r\n"
               "Beginning CALIBRATION PHASE\r\n"
               "Please leave LDR UNCOVERED for 3 seconds...\r\n");
        SerialOutputString(msg, &USART1_PORT);
    }
}

/**
 * @brief Handle the post-calibration pause phase
 */
static void LDR_HandlePostCalibrationPhase(void) {
    uint32_t elapsed = Custom_ElapsedTicks(post_calib_time);
    uint32_t remaining = (elapsed >= POST_CALIB_DELAY_MS) ? 0 : (POST_CALIB_DELAY_MS - elapsed);

    /* Display countdown every second */
    if ((Custom_GetTick() % 1000) == 0 && remaining > 0) {
        uint8_t msg[100];
        sprintf((char*)msg, "Preparing to activate in %d seconds...\r\n", (remaining / 1000) + 1);
        SerialOutputString(msg, &USART1_PORT);

        /* Debug LDR current reading, but don't trigger any detection yet */
        uint16_t ldr_value = LDR_GetRawValue();
        float voltage = (float)ldr_value * 3.3f / 4095.0f;

        /* Determine current status without triggering anything */
        uint8_t is_covered;
        if (uncovered_value > covered_value) {
            is_covered = (ldr_value <= ldr_threshold);
        } else {
            is_covered = (ldr_value >= ldr_threshold);
        }

        /* Additional debug message showing current LDR status */
        uint8_t status_msg[150];
        sprintf((char*)status_msg, "Current LDR reading: %u (%.2fV) - Would be detected as: %s\r\n"
                "Calibration values - Uncovered: %u, Covered: %u, Threshold: %u\r\n"
                "Required for covered detection: %s %u (with hysteresis: %u)\r\n",
                ldr_value, voltage, is_covered ? "COVERED" : "UNCOVERED",
                uncovered_value, covered_value, ldr_threshold,
                (uncovered_value > covered_value) ? "BELOW" : "ABOVE",
                ldr_threshold,
                (uncovered_value > covered_value) ?
                  (ldr_threshold - HYSTERESIS_MARGIN) : (ldr_threshold + HYSTERESIS_MARGIN));
        SerialOutputString(status_msg, &USART1_PORT);
    }

    /* Check if post-calibration delay is complete */
    if (elapsed >= POST_CALIB_DELAY_MS) {
        post_calib_phase = 0;  // End post-calibration phase

        /* Announce active phase */
        uint8_t msg[100];
        sprintf((char*)msg, "SYSTEM NOW ACTIVE - Cover detection enabled!\r\n"
               "LDR will trigger reset when value is %s %u (with hysteresis: %u)\r\n",
               (uncovered_value > covered_value) ? "BELOW" : "ABOVE",
               ldr_threshold,
               (uncovered_value > covered_value) ?
                 (ldr_threshold - HYSTERESIS_MARGIN) : (ldr_threshold + HYSTERESIS_MARGIN));
        SerialOutputString(msg, &USART1_PORT);
    }
}

/**
 * @brief Calibration routine to determine correct threshold
 */
static void LDR_CalibrateThreshold(void) {
    static uint32_t calibration_start = 0;
    static uint8_t calibration_step = 0;
    static uint32_t samples_count = 0;
    static uint32_t samples_sum = 0;
    uint16_t current_value = LDR_GetRawValue();

    // First time setup
    if (calibration_start == 0) {
        calibration_start = Custom_GetTick();
        calibration_step = 0; // Step 0: Calibrate uncovered
        samples_count = 0;
        samples_sum = 0;

        // Turn on all LEDs during calibration
        GPIOE->BSRR = 0xFF << 0;  // Set all 8 LED pins (PE8-PE15)
        return;
    }

    // Collect samples
    samples_sum += current_value;
    samples_count++;

    // Print status every 500ms
    if ((Custom_GetTick() % 500) == 0) {
        uint8_t msg[100];
        if (calibration_step == 0) {
            sprintf((char*)msg, "Calibrating UNCOVERED: Current value = %u\r\n", current_value);
        } else {
            sprintf((char*)msg, "Calibrating COVERED: Current value = %u\r\n", current_value);
        }
        SerialOutputString(msg, &USART1_PORT);
    }

    // Step 0: Measuring uncovered for 3 seconds
    if (calibration_step == 0) {
        if (Custom_ElapsedTicks(calibration_start) > 3000) {
            // Calculate average uncovered value
            uncovered_value = samples_sum / samples_count;

            // Move to next step
            calibration_step = 1;
            calibration_start = Custom_GetTick();
            samples_count = 0;
            samples_sum = 0;

            // Prompt user
            uint8_t msg[100];
            sprintf((char*)msg, "UNCOVERED value = %u\r\nPlease COVER the LDR for 3 seconds...\r\n",
                    uncovered_value);
            SerialOutputString(msg, &USART1_PORT);

            // Flash LEDs to indicate step change
            GPIOE->BSRR = 0xFF << 16;  // Reset all 8 LED pins (PE8-PE15)
            for(volatile int i = 0; i < 100000; i++);
            GPIOE->BSRR = 0xFF << 0;   // Set all 8 LED pins
        }
    }
    // Step 1: Measuring covered for 3 seconds
    else if (calibration_step == 1) {
        if (Custom_ElapsedTicks(calibration_start) > 3000) {
            // Calculate average covered value
            covered_value = samples_sum / samples_count;

            // Calculate threshold - midpoint between covered and uncovered
            if (uncovered_value > covered_value) {
                ldr_threshold = covered_value + ((uncovered_value - covered_value) / 2);
            } else {
                ldr_threshold = uncovered_value + ((covered_value - uncovered_value) / 2);
            }

            // End calibration and start post-calibration phase
            calibration_mode = 0;
            post_calib_phase = 1;
            post_calib_time = Custom_GetTick();

            // Turn off all LEDs
            GPIOE->BSRR = 0xFF << 16;  // Reset all 8 LED pins (PE8-PE15)

            // Report results
            uint8_t msg[200];
            sprintf((char*)msg, "CALIBRATION COMPLETE!\r\n"
                   "UNCOVERED value: %u\r\n"
                   "COVERED value: %u\r\n"
                   "Threshold set to: %u\r\n"
                   "LDR will be considered COVERED when value is %s %u\r\n"
                   "Waiting %d seconds before starting detection...\r\n",
                   uncovered_value, covered_value, ldr_threshold,
                   (uncovered_value > covered_value) ? "BELOW" : "ABOVE",
                   ldr_threshold, POST_CALIB_DELAY_MS/1000);
            SerialOutputString(msg, &USART1_PORT);

            // Reset calibration state for next time
            calibration_start = 0;
            calibration_step = 0;
        }
    }
}

/**
 * @brief Check if the LDR value indicates a reset is needed
 */
/**
 * @brief Check if the LDR value indicates a reset is needed
 */
void LDR_CheckValue(void) {
    uint16_t ldr_value = LDR_GetRawValue();
    float voltage = (float)ldr_value * 3.3f / 4095.0f;  // Convert to voltage

    // If in startup phase, handle startup
    if (startup_phase) {
        LDR_HandleStartupPhase();
        return;
    }

    // If in calibration mode, run calibration
    if (calibration_mode) {
        LDR_CalibrateThreshold();
        return;
    }

    // If in post-calibration pause phase, handle that
    if (post_calib_phase) {
        LDR_HandlePostCalibrationPhase();
        return;
    }

    /* More frequent debug output with detailed status information */
    if ((Custom_GetTick() % 200) == 0) {  // Every 200ms
        uint8_t string_to_send[200];

        // Determine covered status based on calibration values
        uint8_t simple_status;
        if (uncovered_value > covered_value) {
            // Normal case: uncovered has HIGHER value than covered
            simple_status = (ldr_value <= ldr_threshold);
        } else {
            // Inverted case: uncovered has LOWER value than covered
            simple_status = (ldr_value >= ldr_threshold);
        }

        // Calculate hysteresis thresholds
        uint16_t lower_threshold, upper_threshold;
        if (uncovered_value > covered_value) {
            lower_threshold = ldr_threshold - HYSTERESIS_MARGIN;
            upper_threshold = ldr_threshold + HYSTERESIS_MARGIN;
        } else {
            lower_threshold = ldr_threshold - HYSTERESIS_MARGIN;
            upper_threshold = ldr_threshold + HYSTERESIS_MARGIN;
        }

        // Determine status with hysteresis
        uint8_t hysteresis_status;
        if (uncovered_value > covered_value) {
            if (!level_reset_required) {
                // To become covered, must be below lower threshold
                hysteresis_status = (ldr_value <= lower_threshold);
            } else {
                // Once covered, stay covered until above upper threshold
                hysteresis_status = (ldr_value <= upper_threshold);
            }
        } else {
            if (!level_reset_required) {
                // To become covered, must be above upper threshold
                hysteresis_status = (ldr_value >= upper_threshold);
            } else {
                // Once covered, stay covered until below lower threshold
                hysteresis_status = (ldr_value >= lower_threshold);
            }
        }

        // Print comprehensive debug info
        sprintf((char*)string_to_send,
                "LDR STATUS: %s (with hysteresis: %s)\r\n"
                "Reading: %u (%.2fV) | Reset required: %s\r\n"
                "Thresholds - Default: %u | Lower: %u | Upper: %u\r\n",
                simple_status ? "COVERED" : "UNCOVERED",
                hysteresis_status ? "COVERED" : "UNCOVERED",
                ldr_value, voltage,
                level_reset_required ? "YES" : "NO",
                ldr_threshold, lower_threshold, upper_threshold);
        SerialOutputString(string_to_send, &USART1_PORT);
    }

    /* Check if the LDR is covered based on calibration values WITH HYSTERESIS */
    uint8_t is_covered;
    if (uncovered_value > covered_value) {
        // Normal case: uncovered has HIGHER value than covered
        // Add hysteresis to prevent oscillation
        if (!level_reset_required) {
            // To become covered, must be significantly below threshold
            is_covered = (ldr_value <= (ldr_threshold - HYSTERESIS_MARGIN));
        } else {
            // Once already covered, stay covered until clearly uncovered
            is_covered = (ldr_value <= (ldr_threshold + HYSTERESIS_MARGIN));
        }
    } else {
        // Inverted case: uncovered has LOWER value than covered
        if (!level_reset_required) {
            // To become covered, must be significantly above threshold
            is_covered = (ldr_value >= (ldr_threshold + HYSTERESIS_MARGIN));
        } else {
            // Once already covered, stay covered until clearly uncovered
            is_covered = (ldr_value >= (ldr_threshold - HYSTERESIS_MARGIN));
        }
    }

    /* When covered, trigger reset */
    if (is_covered && !level_reset_required) {
        /* Turn on multiple LEDs to confirm they work */
        GPIOE->BSRR = (1 << 8);  // Orange LED on PE8
        GPIOE->BSRR = (1 << 9);  // Green LED on PE9
        GPIOE->BSRR = (1 << 10); // Red LED on PE10
        GPIOE->BSRR = (1 << 11); // Blue LED on PE11

        /* Debug message for LED activation */
        uint8_t led_message[100];
        sprintf((char*)led_message, "COVER DETECTED! LDR: %u (%.2fV) - LEDs ON\r\n",
                ldr_value, voltage);
        SerialOutputString(led_message, &USART1_PORT);

        /* Set reset flag */
        level_reset_required = 1;

        /* Stop movement */
        Timer_StopMovement();

        /* Output message */
        uint8_t msg[100];
        sprintf((char*)msg, "Level restart required. Press button to restart.\r\n");
        SerialOutputString(msg, &USART1_PORT);
    }
}
/**
 * @brief Check if level reset is required
 * @return 1 if reset required, 0 otherwise
 */
uint8_t LDR_IsResetRequired(void) {
    /* Always return 0 during startup, calibration, or post-calibration phases */
    if (startup_phase || calibration_mode || post_calib_phase) {
        return 0;
    }
    return level_reset_required;
}

/**
 * @brief Clear the reset flag (call after button press)
 */
void LDR_ClearResetFlag(void) {
    level_reset_required = 0;

    /* Turn off ALL LEDs */
    GPIOE->BSRR = 0xFF << 16;  // Reset all 8 LED pins (PE8-PE15)

    /* Output message */
    uint8_t string_to_send[64];
    sprintf((char*)string_to_send, "Level restarted! LEDs turned off.\r\n");
    SerialOutputString(string_to_send, &USART1_PORT);
}

/* Private implementations of the initialization functions */

// Enable the clocks for desired peripherals (GPIOA, C and E)
static void LDR_EnableClocks(void) {
    RCC->AHBENR |= RCC_AHBENR_GPIOAEN | RCC_AHBENR_GPIOCEN | RCC_AHBENR_GPIOEEN;
}

// Initialize the discovery board I/O (just outputs: inputs are selected by default)
static void LDR_InitializeBoardIO(void) {
    // Get a pointer to the second half word of the MODER register (for outputs pe8-15)
    uint16_t *led_output_registers = ((uint16_t *)&(GPIOE->MODER)) + 1;
    *led_output_registers = 0x5555;  // Sets all 8 pins (PE8-PE15) as outputs

    // Ensure all LEDs are off initially
    GPIOE->BSRR = 0xFF << 16;  // Reset all 8 LED pins (PE8-PE15)

    // Test blink ALL LEDs to confirm they work
    for (int i = 8; i <= 15; i++) {
        GPIOE->BSRR = (1 << i);  // Turn on LED
        for(volatile int j = 0; j < 50000; j++); // Shorter delay
        GPIOE->BSRR = (1 << (i + 16));  // Turn off LED
    }

    // Debug message
    uint8_t string_to_send[64];
    sprintf((char*)string_to_send, "LED test complete\r\n");
    SerialOutputString(string_to_send, &USART1_PORT);
}

// Enable and initialize the ADC
static void LDR_EnableADC(void) {
    // Enable ADC clock
    RCC->AHBENR |= RCC_AHBENR_ADC12EN;
    ADC12_COMMON->CCR |= ADC12_CCR_CKMODE_0;

    // Enable ADC internal voltage regulator (ADCREG)
    ADC1->CR &= ~ADC_CR_ADVREGEN;               // Set to 00 (reset)
    ADC1->CR |= ADC_CR_ADVREGEN_0;              // Set to 01 (enabled)

    // Wait for startup time
    for (volatile int i = 0; i < 1000; i++);

    // Calibrate ADC
    ADC1->CR &= ~ADC_CR_ADCALDIF;               // set ADCALDIF=0 for single-ended input mode
    ADC1->CR |= ADC_CR_ADCAL;
    while ((ADC1->CR & ADC_CR_ADCAL) == ADC_CR_ADCAL);  // wait until ADCAL=0

    // Configure ADC sequence
    ADC1->SQR1 = 0;                             // clear existing channel requests
    ADC1->SQR1 |= 0x01 << ADC_SQR1_SQ1_Pos;     // request channel 1
    ADC1->SQR1 |= 0x00 << ADC_SQR1_L_Pos;       // sequence length = 1 conversion

    // Activate continuous mode
    ADC1->CFGR |= ADC_CFGR_CONT;

    // Turn on ADC
    ADC1->CR |= ADC_CR_ADEN;
    while (!(ADC1->ISR & ADC_ISR_ADRDY));       // wait until ADRDY = 1

    // Request the process to start
    ADC1->CR |= ADC_CR_ADSTART;
}

// Read the ADC value
static uint16_t LDR_ReadADC(void) {
    while (!(ADC1->ISR & ADC_ISR_EOC));   // Wait for end of conversion
    return (uint16_t) ADC1->DR;           // Return 12-bit result
}
