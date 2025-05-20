/**
 * @file gyro.c
 * @brief Gyroscope control module with shake and jerk motion effects
 *
 * This file implements the control interface for the gyroscope sensor (I3G4250D)
 * and adds artificial motion effects (shake and jerk) to create a challenging
 * control experience for the drink tray game. The module handles:
 * - Gyroscope initialization and calibration
 * - Reading rotation rates from the gyroscope
 * - Filtering and processing gyro data
 * - Generating artificial shake and jerk motions
 * - Converting gyro angles to servo commands
 */

#include "gyro.h"
#include "timer.h"

/* External handlers declared in main.c */
extern SPI_HandleTypeDef hspi1;   // SPI interface for gyroscope communication
extern TIM_HandleTypeDef htim2;   // Timer for PWM generation to servos
//extern UART_PORT_t USART1_PORT; // Serial port for debug output

/* Device identification variable */
uint8_t gyro_who_am_i_value = 0;  // Stores device ID read from WHO_AM_I register --> debugging value

volatile uint8_t level_restart_flag = 0;

/* Calibration offsets - used to compensate for gyro sensor bias */
static float gyro_offset_x = 0.0f;  // X-axis offset (roll)
static float gyro_offset_y = 0.0f;  // Y-axis offset (pitch/tilt)
static float gyro_offset_z = 0.0f;  // Z-axis offset (yaw/pan)

/* Filter variables - used for smoothing gyro readings */
static float filtered_x = 0.0f;        // Filtered X-axis rotation rate
static float filtered_y = 0.0f;        // Filtered Y-axis rotation rate
static float filtered_z = 0.0f;        // Filtered Z-axis rotation rate
static float filter_strength = 0.8f;   // Filter coefficient (0.0-1.0, higher = smoother but laggier)
static uint8_t filter_initialized = 0; // Flag to initialize filter with first reading

/* Shake and jerk variables - control artificial motion effects */
static uint32_t last_jerk_time = 0;    // Timestamp when last jerk started
static uint32_t jerk_duration = 0;     // Duration of current jerk in milliseconds
static int16_t jerk_pan_amount = 0;    // Jerk amplitude for pan axis
static int16_t jerk_tilt_amount = 0;   // Jerk amplitude for tilt axis
static uint8_t jerk_active = 0;        // Flag indicating if jerk is currently active
static uint8_t shake_phase = 0;        // Phase counter for continuous shake pattern

/* Motion limits - protects hardware from excessive movement */
#define MAX_TILT_ANGLE 10.0f  // Maximum tilt angle in degrees (up/down)
                              // Prevents tray from tilting too far and spilling drinks
#define MAX_PAN_ANGLE 180.0f  // Maximum pan angle in degrees (left/right)
                              // Not used currently

// INTENSITY PARAMETERS FOR SHAKE AND JERK EFFECTS
// These arrays define parameters for each difficulty level (0, 1, 2)
static const int16_t shake_intensities[3] = {90, 120, 160};  // Amplitude of shake effect
                                                             // Higher values = stronger shaking
static const int16_t jerk_strengths[3] = {120, 240, 360};    // Strength of sudden jerks
                                                             // Higher values = stronger jerks
static const uint32_t jerk_chances[3] = {40, 25, 15};        // Frequency of jerks (lower = more frequent)
                                                             // Values are modulo divisors of system ticks
static const uint32_t jerk_durations[3] = {500, 350, 250};   // Duration of jerks in milliseconds
                                                             // Lower values = quicker, sharper jerks

/**
 * @brief  Initialize the gyroscope sensor
 * @details Configures the sensor's output data rate, full scale, and axes
 *          then verifies device identity via the WHO_AM_I register
 * @retval 0 if initialization failed, 1 if successful
 */
uint8_t Gyro_Init(void)
{
    uint8_t txData[2];       // Buffer for SPI transmission data
    uint8_t rxData = 0;      // Buffer for SPI received data

    /* Configure control registers */
    uint8_t ctrl1 = 0x0F;    // 0000 1111: Normal power mode, 95Hz ODR, X/Y/Z axes enabled
    uint8_t ctrl4 = 0x10;    // 0001 0000: 500 dps full scale, continuous update, little endian

    /* Read WHO_AM_I register to verify device identity */
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_RESET); // Select device by pulling CS low

    /* Send register address with read bit set */
    txData[0] = GYRO_WHO_AM_I_ADDR | 0x80; // Set MSB (read bit) to 1 for read operation
    HAL_SPI_Transmit(&hspi1, txData, 1, 100);

    /* Read the data from the register */
    HAL_SPI_Receive(&hspi1, &rxData, 1, 100);

    /* Store the WHO_AM_I value */
    gyro_who_am_i_value = rxData;

    /* Deselect device by pulling CS high */
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_SET);

    /* Check if WHO_AM_I value matches expected device ID */
    if (gyro_who_am_i_value != L3GD20_WHO_AM_I_VALUE &&
        gyro_who_am_i_value != I3G4250D_WHO_AM_I_VALUE)
    {
        return 0; /* Error: wrong device or communication failure */
    }

    /* Configure CTRL_REG1 (data rate, power mode, axes enable) */
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_RESET); // Select device
    txData[0] = GYRO_CTRL_REG1_ADDR;  // Register address (no read bit)
    txData[1] = ctrl1;                // Register value to write
    HAL_SPI_Transmit(&hspi1, txData, 2, 100);
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_SET); // Deselect device

    /* Configure CTRL_REG4 (full scale, update mode, endianness) */
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_RESET); // Select device
    txData[0] = GYRO_CTRL_REG4_ADDR;  // Register address
    txData[1] = ctrl4;                // Register value
    HAL_SPI_Transmit(&hspi1, txData, 2, 100);
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_SET); // Deselect device

    /* Reset filter variables for clean start */
    filtered_x = 0.0f;
    filtered_y = 0.0f;
    filtered_z = 0.0f;
    filter_initialized = 0;

    return 1; //successful value
}

/**
 * @brief  Read raw data from a single gyroscope axis
 * @details Performs SPI communication to read a 16-bit value from the low and high byte registers
 * @param  reg_addr_l: Address of the low byte register
 * @param  reg_addr_h: Address of the high byte register
 * @retval 16-bit signed value from the axis
 */
int16_t Gyro_ReadAxis(uint8_t reg_addr_l, uint8_t reg_addr_h)
{
    uint8_t txData;        // SPI transmission buffer
    uint8_t rxData[2];     // SPI receive buffer for low and high bytes
    int16_t raw_value;     // Combined 16-bit value

    // Reading low byte
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_RESET); // Select device

    txData = reg_addr_l | 0x80;  // Set read bit (MSB to 1)
    HAL_SPI_Transmit(&hspi1, &txData, 1, 100);
    HAL_SPI_Receive(&hspi1, &rxData[0], 1, 100);

    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_SET); // Deselect device

    // Reading high byte
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_RESET); // Select device

    txData = reg_addr_h | 0x80;  // Set read bit (MSB to 1)
    HAL_SPI_Transmit(&hspi1, &txData, 1, 100);
    HAL_SPI_Receive(&hspi1, &rxData[1], 1, 100);

    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_SET); // Deselect device

    /* Combine high and low bytes into 16-bit value */
    raw_value = (int16_t)((rxData[1] << 8) | rxData[0]);

    return raw_value;
}

/**
 * @brief  Read and process data from all three gyroscope axes
 * @details Reads raw data, applies calibration offsets, and filtering
 * @param  pGyroXYZ: Pointer to array where the processed rotation rates will be stored
 * @retval None
 */
void Gyro_ReadXYZ(float* pGyroXYZ)
{
    int16_t raw_data[3];      // Raw 16-bit values from the gyroscope
    float sensitivity;        // Sensitivity factor based on full scale setting
    float current_values[3];  // Temporary holder for unfiltered values

    /* Read raw data from all three axes */
    raw_data[0] = Gyro_ReadAxis(GYRO_OUT_X_L_ADDR, GYRO_OUT_X_H_ADDR); // X-axis (roll)
    raw_data[1] = Gyro_ReadAxis(GYRO_OUT_Y_L_ADDR, GYRO_OUT_Y_H_ADDR); // Y-axis (pitch/tilt)
    raw_data[2] = Gyro_ReadAxis(GYRO_OUT_Z_L_ADDR, GYRO_OUT_Z_H_ADDR); // Z-axis (yaw/pan)

    /* Check CTRL_REG4 to determine the sensitivity based on full scale selection */
    uint8_t txData, rxData, full_scale;

    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_RESET); // Select device

    txData = GYRO_CTRL_REG4_ADDR | 0x80;  // Read CTRL_REG4
    HAL_SPI_Transmit(&hspi1, &txData, 1, 100);
    HAL_SPI_Receive(&hspi1, &rxData, 1, 100);

    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_SET); // Deselect device

    /* Extract full scale bits (4-5) from CTRL_REG4 */
    full_scale = (rxData >> 4) & 0x03;

    /* Determine sensitivity based on full scale setting
     * gyroscope can be configured to measure angular rates within different ranges controlled by the 'full scal'e setting in
     * CTRL_REG4
     * Each full scale setting has a different sensitivity value
     * */


    switch(full_scale)
    {
        case 0:  /* 250 dps (degrees per second) */
            sensitivity = 8.75f / 1000.0f;  /* 8.75 mdps/digit */
            break;
        case 1:  /* 500 dps */
            sensitivity = 17.5f / 1000.0f;  /* 17.5 mdps/digit */
            break;
        case 2:  /* 2000 dps */
        case 3:  /* 2000 dps (both settings use same sensitivity) */
            sensitivity = 70.0f / 1000.0f;  /* 70 mdps/digit */
            break;
        default:
            sensitivity = 8.75f / 1000.0f;  /* Default to most sensitive */
            break;
    }

    /* Convert raw values to degrees per second and apply calibration offsets */
    current_values[0] = (float)raw_data[0] * sensitivity - gyro_offset_x;
    current_values[1] = (float)raw_data[1] * sensitivity - gyro_offset_y;
    current_values[2] = (float)raw_data[2] * sensitivity - gyro_offset_z;

    /* Apply low-pass filter to smooth out noise */
    if (!filter_initialized) {
        /* First reading: initialize filter with current values */
        filtered_x = current_values[0];
        filtered_y = current_values[1];
        filtered_z = current_values[2];
        filter_initialized = 1;
    } else {
        /* Apply exponential moving average filter:
           new_filtered = α * old_filtered + (1-α) * current_value
           where α is filter_strength (0.0-1.0)
           Higher α = smoother but laggier response */
        filtered_x = filter_strength * filtered_x + (1.0f - filter_strength) * current_values[0];
        filtered_y = filter_strength * filtered_y + (1.0f - filter_strength) * current_values[1];
        filtered_z = filter_strength * filtered_z + (1.0f - filter_strength) * current_values[2];
    }

    /* Store filtered values in the output array */
    pGyroXYZ[0] = filtered_x;  // X-axis (roll)
    pGyroXYZ[1] = filtered_y;  // Y-axis (pitch/tilt)
    pGyroXYZ[2] = filtered_z;  // Z-axis (yaw/pan)
}

/**
 * @brief  Calibrate the gyroscope by calculating offsets
 * @details Takes multiple readings while gyro is stationary to determine the
 *          zero-rate offset (bias) for each axis
 * @param  num_samples: Number of samples to average (higher = more accurate but slower)
 * @retval None
 */
void Gyro_Calibrate(uint16_t num_samples)
{
    float sum_x = 0.0f, sum_y = 0.0f, sum_z = 0.0f;  // Sums for calculating averages
    float temp_readings[3];  // Temporary buffer for gyro readings
    uint16_t i;

    /* Reset offsets before calibration */
    gyro_offset_x = 0.0f;
    gyro_offset_y = 0.0f;
    gyro_offset_z = 0.0f;

    /* Reset filter for calibration */
    filter_initialized = 0;

    /* Wait for gyro to stabilize after reset */
    Custom_Delay(100);

    /* Collect multiple samples to average */
    for (i = 0; i < num_samples; i++) {
        Gyro_ReadXYZ(temp_readings);  // Read current values
        sum_x += temp_readings[0];    // Accumulate X readings
        sum_y += temp_readings[1];    // Accumulate Y readings
        sum_z += temp_readings[2];    // Accumulate Z readings
        Custom_Delay(5);              // Short delay between readings
    }

    /* Calculate average offset (bias) for each axis */
    gyro_offset_x = sum_x / num_samples;
    gyro_offset_y = sum_y / num_samples;
    gyro_offset_z = sum_z / num_samples;

    /* Reset filter after calibration */
    filter_initialized = 0;
}

/**
 * @brief  Set the low-pass filter strength
 * @details Adjusts how aggressively the gyro readings are smoothed
 * @param  strength: Filter coefficient (0.0-0.99)
 *         0.0 = no filtering (raw values)
 *         0.99 = maximum filtering (very slow response)
 * @retval None
 */
void Gyro_SetFilterStrength(float strength)
{
    /* Clamp filter strength to valid range */
    if (strength < 0.0f) strength = 0.0f;
    if (strength > 0.99f) strength = 0.99f; /* Avoid exactly 1.0 which would freeze values */

    filter_strength = strength;

    /* Reset filter when changing strength to avoid jumps */
    filter_initialized = 0;
}

/**
 * @brief  Initialize shake and jerk effect variables
 * @details Sets up the state machine for artificial motion effects
 * @retval None
 */
void Gyro_InitShakeAndJerk(void)
{
    last_jerk_time = 0;     // Reset jerk timing
    jerk_duration = 0;      // Clear duration
    jerk_pan_amount = 0;    // Reset pan jerk amplitude
    jerk_tilt_amount = 0;   // Reset tilt jerk amplitude
    jerk_active = 0;        // No active jerk
    shake_phase = 0;        // Reset shake oscillation phase
}

/**
 * @brief  Update shake and jerk state machine based on current cycle and time
 * @details Controls the timing and intensity of shake and jerk effects
 * @param  current_cycle: Current difficulty cycle (0-2)
 * @param  currentTime: Current system tick count
 * @retval None
 */
void Gyro_UpdateShakeAndJerk(uint8_t current_cycle, uint32_t currentTime)
{
    /* Ensure cycle is within bounds */
    if (current_cycle >= 3) {
        current_cycle = 2;  // Clamp to highest difficulty if out of range
    }

    /* Get settings for current cycle from parameter arrays */
    int16_t jerk_strength = jerk_strengths[current_cycle];
    uint32_t jerk_chance = jerk_chances[current_cycle];
    uint32_t this_jerk_duration = jerk_durations[current_cycle];

    /* Update shake phase counter (controls oscillation pattern) */
    shake_phase = (shake_phase + 1) % 100;  // Cycles 0-99

    /* Jerk state machine logic */
    if (jerk_active) {
        /* If jerk is active, check if it should end */
        float progress = (float)Custom_ElapsedTicks(last_jerk_time) / (float)jerk_duration;

        if (progress >= 1.0f) {
            /* Jerk has completed its duration */
            jerk_active = 0;
        }
    }
    else if (currentTime % jerk_chance == 0) {
        /* Randomly trigger a new jerk based on jerk_chance
           (lower jerk_chance = more frequent jerks) */
        jerk_active = 1;
        last_jerk_time = currentTime;
        jerk_duration = this_jerk_duration;

        /* Select a random direction for the jerk */
        uint8_t jerk_direction = currentTime % 6;  // 6 possible directions
        switch (jerk_direction) {
            case 0: // Pan left
                jerk_pan_amount = -jerk_strength;
                jerk_tilt_amount = 0;
                break;
            case 1: // Pan right
                jerk_pan_amount = jerk_strength;
                jerk_tilt_amount = 0;
                break;
            case 2: // Tilt up
                jerk_pan_amount = 0;
                jerk_tilt_amount = -jerk_strength;
                break;
            case 3: // Tilt down
                jerk_pan_amount = 0;
                jerk_tilt_amount = jerk_strength;
                break;
            case 4: // Diagonal up-right
                jerk_pan_amount = jerk_strength * 0.7f;  // Reduced diagonal strength
                jerk_tilt_amount = -jerk_strength * 0.7f;
                break;
            case 5: // Diagonal down-left
                jerk_pan_amount = -jerk_strength * 0.7f;
                jerk_tilt_amount = jerk_strength * 0.7f;
                break;
        }

        /* For higher difficulty levels, occasionally add extra strong jerks */
        if (current_cycle >= 1 && (currentTime % 100 < 20)) {  // 20% chance of strong jerk in levels 2-3
            jerk_pan_amount *= 1.5f;   // 50% stronger jerk
            jerk_tilt_amount *= 1.5f;
        }
    }
}

/**
 * @brief  Calculate current shake values to apply to servos
 * @details Combines oscillation patterns with intensity based on current difficulty
 * @param  shake_pan: Pointer to store pan axis shake value
 * @param  shake_tilt: Pointer to store tilt axis shake value
 * @retval None
 */
void Gyro_GetShakeValues(int16_t* shake_pan, int16_t* shake_tilt)
{
    uint8_t current_cycle = Timer_GetCycleCount();

    /* Ensure cycle is within bounds */
    if (current_cycle >= 3) current_cycle = 2;

    /* Get shake intensity for current cycle */
    int16_t shake_intensity = shake_intensities[current_cycle];

    /* Calculate shake factor using sine/cosine pattern for complex oscillation */
    float shake_factor = sinf((float)shake_phase * 0.063f) * cosf((float)shake_phase * 0.1f);
    /* The different frequencies (0.063f and 0.1f) create an irregular, unpredictable pattern */

    /* Add randomness to shake by creating occasional spikes */
    if (shake_phase % 10 == 0) {  // Every 10 phases (10% of the time)
        /* Add a random spike to the shake to create unpredictable motion */
        shake_factor *= 2.5f;  // Amplify the shake effect significantly
    }

    /* Calculate final shake values for each axis */
    *shake_pan = shake_intensity * shake_factor;              // Full intensity for pan
    *shake_tilt = shake_intensity * shake_factor * 0.7f;      // 70% intensity for tilt
                                                             // (tilt is more sensitive)
}

/**
 * @brief  Calculate current jerk values to apply to servos
 * @details Provides jerk magnitudes and the current application factor
 * @param  jerk_pan: Pointer to store jerk pan amount
 * @param  jerk_tilt: Pointer to store jerk tilt amount
 * @param  jerk_factor: Pointer to store jerk application factor (0.0-1.0)
 * @retval None
 */
void Gyro_GetJerkValues(int16_t* jerk_pan, int16_t* jerk_tilt, float* jerk_factor)
{
    /* Set jerk amounts from current jerk state */
    *jerk_pan = jerk_pan_amount;
    *jerk_tilt = jerk_tilt_amount;
    *jerk_factor = 0.0f;  // Default: no jerk applied

    if (jerk_active) {
        /* Calculate jerk progress (0.0 - 1.0) */
        float progress = (float)Custom_ElapsedTicks(last_jerk_time) / (float)jerk_duration;

        if (progress < 1.0f) {
            /* Apply jerk effect with easing for natural motion */
            if (progress < 0.2f) {
                /* Quick ramp up (first 20% of duration) */
                *jerk_factor = progress / 0.2f;  // Linear ramp from 0.0 to 1.0
            } else {
                /* Gradual decay (remaining 80% of duration) */
                *jerk_factor = 1.0f - ((progress - 0.2f) / 0.8f);  // Linear decay from 1.0 to 0.0
            }
            /* This creates a quick-in, slow-out effect that feels natural */
        }
    }
}

/**
 * @brief  Check if jerk is currently active
 * @retval 1 if jerk is active, 0 if not
 */
uint8_t Gyro_IsJerkActive(void)
{
    return jerk_active;
}

/**
 * @brief  Get character representing jerk status for debug display
 * @retval 'J' if jerk is active, '-' if not
 */
char Gyro_GetJerkStatusChar(void)
{
    return jerk_active ? 'J' : '-';
}

/**
 * @brief  Reset shake and jerk states to defaults
 * @details Called when movement is disabled to ensure clean restart
 * @retval None
 */
void Gyro_ResetShakeAndJerk(void)
{
    jerk_active = 0;
    shake_phase = 0;
}

/**
 * @brief  Main processing function for motion control
 * @details Processes gyro data, calculates angles, applies artificial effects,
 *          and updates servo positions
 * @param  gyroData: Array containing gyro rotation rates (X,Y,Z)
 * @param  angles: Array containing accumulated angles (X,Y,Z)
 * @param  deltaTime: Time elapsed since last update (seconds)
 * @param  currentTime: Current system tick count
 * @param  pan_pulse: Pointer to store pan servo pulse width
 * @param  tilt_pulse: Pointer to store tilt servo pulse width
 * @param  string_to_send: Buffer for debug output string
 * @retval None
 */
void Gyro_ProcessMotionAndUpdateServos(
    float* gyroData,
    float* angles,
    float deltaTime,
    uint32_t currentTime,
    uint32_t* pan_pulse,
    uint32_t* tilt_pulse,
    uint8_t* string_to_send)
{
    /* Update angle by integrating rotation rate over time */
    angles[0] += gyroData[0] * deltaTime;  // X-axis (roll) - not used for servos
    angles[1] += gyroData[1] * deltaTime;  // Y-axis (pitch/tilt)
    angles[2] += gyroData[2] * deltaTime;  // Z-axis (yaw/pan)

    /* Apply deadzone to prevent minor drift when stationary */
    if (fabsf(angles[1]) < 0.5f) angles[1] = 0.0f;  // Ignore very small tilt movements
    if (fabsf(angles[2]) < 0.5f) angles[2] = 0.0f;  // Ignore very small pan movements

    /* Apply angle limits to protect hardware */
    if (angles[1] > MAX_TILT_ANGLE) angles[1] = MAX_TILT_ANGLE;         // Limit maximum tilt up
    else if (angles[1] < -MAX_TILT_ANGLE) angles[1] = -MAX_TILT_ANGLE;  // Limit maximum tilt down

    // Optional: Add pan limits if desired
    // if (angles[2] > MAX_PAN_ANGLE) angles[2] = MAX_PAN_ANGLE;
    // else if (angles[2] < -MAX_PAN_ANGLE) angles[2] = -MAX_PAN_ANGLE;

    /* Get current difficulty cycle */
    uint8_t current_cycle = Timer_GetCycleCount();

    /* Get current dynamic gain based on cycle (harder levels have higher gain) */
    float current_gain = Timer_GetCurrentGain();
    float gain_multiplier = 1.0f + current_gain;  // Convert gain to multiplier (1.0-1.6)

    /* Map gyro angles to servo positions with variable gain */
    /* The direction signs are set to ensure:
       - When gyro tilts forward, tray tilts forward
       - When gyro pans left, tray pans left */
    *pan_pulse = SERVO_CENTER_POSITION - (int)(angles[2] * 10.0f * gain_multiplier);  // Inverted for correct direction
    *tilt_pulse = SERVO_CENTER_POSITION + (int)(angles[1] * 10.0f * gain_multiplier); // Inverted for correct direction

    /* Update the shake and jerk states based on current difficulty and time */
    Gyro_UpdateShakeAndJerk(current_cycle, currentTime);

    /* Calculate shake values to apply */
    int16_t shake_pan, shake_tilt;
    Gyro_GetShakeValues(&shake_pan, &shake_tilt);

    /* Apply shake to servo positions */
    *pan_pulse += shake_pan;   // Add pan shake offset
    *tilt_pulse += shake_tilt; // Add tilt shake offset

    /* Calculate jerk values to apply if active */
    int16_t jerk_pan, jerk_tilt;
    float jerk_factor;
    Gyro_GetJerkValues(&jerk_pan, &jerk_tilt, &jerk_factor);

    if (Gyro_IsJerkActive()) {
        /* Apply jerk effect to servo positions, scaled by current jerk factor */
        *pan_pulse += jerk_pan * jerk_factor;
        *tilt_pulse += jerk_tilt * jerk_factor;
    }

    /* Limit servo values to safe operating range (1000-2000 μs) */
    *pan_pulse = (*pan_pulse < 1000) ? 1000 : ((*pan_pulse > 2000) ? 2000 : *pan_pulse);
    *tilt_pulse = (*tilt_pulse < 1000) ? 1000 : ((*tilt_pulse > 2000) ? 2000 : *tilt_pulse);

    /* Update PWM values to move servos */
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, *pan_pulse);  // Update pan servo
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, *tilt_pulse); // Update tilt servo

    /* Prepare debug string if buffer is provided */
    if (string_to_send != NULL) {
        /* Get current cycle and convert gain to percentage for display */
        int16_t gain_pct = (int16_t)(current_gain * 100);

        /* Format debug string with current status */
        sprintf((char*)string_to_send, "Cyc:%d G:%d%% S:%d %c P:%lu T:%lu\r\n",
                current_cycle + 1,                // Current cycle (1-3)
                gain_pct,                         // Gain percentage
                shake_pan,                        // Current shake amount
                Gyro_GetJerkStatusChar(),         // Jerk status indicator
                *pan_pulse,                       // Pan servo pulse width
                *tilt_pulse);                     // Tilt servo pulse width

        /* Output to UART (commented out) */
        //SerialOutputString(string_to_send, &USART1_PORT);
    }
}

/**
 * @brief  Center both servos at their neutral position
 * @details Used when movement is inactive or to initialize servos
 * @retval None
 */
void Gyro_CenterServos(void)
{
    /* Set both servos to center position (typically 1500μs) */
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, SERVO_CENTER_POSITION);  // Center pan
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, SERVO_CENTER_POSITION);  // Center tilt
}

/**
 * @brief  Reset accumulated angles to zero
 * @details Typically called when movement is disabled
 * @param  angles: Array of angles to reset
 * @retval None
 */
void Gyro_ResetAngles(float* angles)
{
    if (angles != NULL) {
        angles[0] = 0.0f;  // Reset roll angle
        angles[1] = 0.0f;  // Reset pitch/tilt angle
        angles[2] = 0.0f;  // Reset yaw/pan angle
    }
}

/**
  * @brief  Handle level restart when flag is set
  * @details Resets level and shows restart message when triggered
  * @retval None
  */
void Gyro_HandleLevelRestart(void)
{
    if (level_restart_flag) {
        /* Reset the flag */
        level_restart_flag = 0;

        /* Reset the current level */
        Timer_RestartCurrentLevel();

        /* Reset angles and motion effects */
        Gyro_ResetShakeAndJerk();

        /* Center servos */
        Gyro_CenterServos();

        /* Output message to inform user to try level again */
        uint8_t string_to_send[64];
        sprintf((char*)string_to_send, "Level failed! Try level %d again. Press button to start.\r\n",
                Timer_GetCycleCount() + 1);
        //SerialOutputString(string_to_send, &USART1_PORT);
    }
}
