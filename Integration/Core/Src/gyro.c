#include "gyro.h"
#include "timer.h"  // For Custom_Delay function
#include <math.h>   // For fabsf function

/* External SPI handler declared in main.c */
extern SPI_HandleTypeDef hspi1; //SPI handle used for communication

/* Store the WHO_AM_I value */
uint8_t gyro_who_am_i_value = 0; //stores device ID

/* Calibration offsets */
static float gyro_offset_x = 0.0f;
static float gyro_offset_y = 0.0f;
static float gyro_offset_z = 0.0f;

/* Filter variables */
static float filtered_x = 0.0f;
static float filtered_y = 0.0f;
static float filtered_z = 0.0f;
static float filter_strength = 0.8f; // Default filter strength (0.0-1.0)
static uint8_t filter_initialized = 0; // Flag to indicate if filter has been initialized

/* Movement tracking variables */
static float gyro_data[3] = {0}; // Angular rates (X,Y,Z) in degrees/second
static float accumulated_angle[3] = {0}; // Accumulated angles (X,Y,Z) in degrees

/* Shake and jerk variables */
static uint32_t lastJerkTime = 0;
static uint32_t jerkDuration = 0;
static int16_t jerkPanAmount = 0;
static int16_t jerkTiltAmount = 0;
static uint8_t jerkActive = 0;
static uint8_t shakePhase = 0;

/**
  * @brief  Configures the gyroscope and verifies its identity
  * @retval 0 if error, 1 if successful
  */
uint8_t Gyro_Init(void)
{
    /* Original Gyro_Init code here */
    uint8_t txData[2]; //buffer for data to transmit
    uint8_t rxData = 0;  //buffer for received data
    uint8_t ctrl1 = 0x0F;  /* 0000 1111: Normal mode, XYZ enabled, 95Hz ODR */
    uint8_t ctrl4 = 0x10;  /* 0001 0000: 500 dps, continuous update, little endian */

    /* Check WHO_AM_I register */
    GPIOE->BSRR = (1 << (3 + 16)); // Set PE3 (CS_I2C_SPI_Pin) LOW

    /* Send register address with read bit set */
    txData[0] = GYRO_WHO_AM_I_ADDR | 0x80; /* Set read bit (MSB to 1) */
    HAL_SPI_Transmit(&hspi1, txData, 1, 100);

    /* Read the data from the register */
    HAL_SPI_Receive(&hspi1, &rxData, 1, 100);

    /* Store the WHO_AM_I value */
    gyro_who_am_i_value = rxData;

    /* Set CS pin high to deselect the device */
    GPIOE->BSRR = (1 << 3); // Set PE3 (CS_I2C_SPI_Pin) HIGH

    /* Check if WHO_AM_I value is one of the valid values */
    if (gyro_who_am_i_value != L3GD20_WHO_AM_I_VALUE &&
        gyro_who_am_i_value != I3G4250D_WHO_AM_I_VALUE)
    {
        return 0; /* Error: incorrect WHO_AM_I value */
    }

    /* Configure CTRL_REG1 (data rate, power mode, axes enable) */
    GPIOE->BSRR = (1 << (3 + 16)); // Set PE3 (CS_I2C_SPI_Pin) LOW
    txData[0] = GYRO_CTRL_REG1_ADDR;
    txData[1] = ctrl1;
    HAL_SPI_Transmit(&hspi1, txData, 2, 100);
    GPIOE->BSRR = (1 << 3); // Set PE3 (CS_I2C_SPI_Pin) HIGH

    /* Configure CTRL_REG4 */
    GPIOE->BSRR = (1 << (3 + 16)); // Set PE3 (CS_I2C_SPI_Pin) LOW
    txData[0] = GYRO_CTRL_REG4_ADDR;
    txData[1] = ctrl4;
    HAL_SPI_Transmit(&hspi1, txData, 2, 100);
    GPIOE->BSRR = (1 << 3); // Set PE3 (CS_I2C_SPI_Pin) HIGH

    /* Reset filter variables */
    filtered_x = 0.0f;
    filtered_y = 0.0f; // Fixed typo
    filtered_z = 0.0f;
    filter_initialized = 0;

    /* Reset movement tracking variables */
    Gyro_ResetAngles();

    return 1; /* Success */
}

/**
  * @brief  Reads raw data from a register
  * @param  reg_addr_l: address of the low byte register
  * @param  reg_addr_h: address of the high byte register
  * @retval 16-bit signed value read from the registers
  */
int16_t Gyro_ReadAxis(uint8_t reg_addr_l, uint8_t reg_addr_h)
{
    uint8_t txData;
    uint8_t rxData[2];
    int16_t raw_value;

    /* Read low byte */
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_RESET); // Fixed port to GPIOE

    txData = reg_addr_l | 0x80;  /* Set read bit (MSB to 1) */
    HAL_SPI_Transmit(&hspi1, &txData, 1, 100);
    HAL_SPI_Receive(&hspi1, &rxData[0], 1, 100);

    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_SET); // Fixed port to GPIOE

    /* Read high byte */
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_RESET); // Fixed port to GPIOE

    txData = reg_addr_h | 0x80;  /* Set read bit (MSB to 1) */
    HAL_SPI_Transmit(&hspi1, &txData, 1, 100);
    HAL_SPI_Receive(&hspi1, &rxData[1], 1, 100);

    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_SET); // Fixed port to GPIOE

    /* Combine high and low bytes */
    raw_value = (int16_t)((rxData[1] << 8) | rxData[0]);

    return raw_value;
}

/**
  * @brief  Reads angular rate data from all three axes, applies calibration and filtering
  * @param  pGyroXYZ: pointer to array where the three angular rate values will be stored (in dps)
  * @retval None
  */
void Gyro_ReadXYZ(float* pGyroXYZ)
{
    int16_t raw_data[3];
    float sensitivity;
    float current_values[3];

    /* Read raw data from all three axes */
    raw_data[0] = Gyro_ReadAxis(GYRO_OUT_X_L_ADDR, GYRO_OUT_X_H_ADDR);
    raw_data[1] = Gyro_ReadAxis(GYRO_OUT_Y_L_ADDR, GYRO_OUT_Y_H_ADDR);
    raw_data[2] = Gyro_ReadAxis(GYRO_OUT_Z_L_ADDR, GYRO_OUT_Z_H_ADDR);

    /* Check CTRL_REG4 to determine the sensitivity based on full scale selection */
    uint8_t txData, rxData, full_scale;

    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_RESET); // Fixed port to GPIOE

    txData = GYRO_CTRL_REG4_ADDR | 0x80;  /* Set read bit (MSB to 1) */
    HAL_SPI_Transmit(&hspi1, &txData, 1, 100);
    HAL_SPI_Receive(&hspi1, &rxData, 1, 100);

    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_SET); // Fixed port to GPIOE

    /* Extract the full scale value (bits 4-5) */
    full_scale = (rxData >> 4) & 0x03;

    /* Determine sensitivity based on full scale */
    switch(full_scale)
    {
        case 0:  /* 250 dps */
            sensitivity = 8.75f / 1000.0f;  /* 8.75 mdps/digit */
            break;
        case 1:  /* 500 dps */
            sensitivity = 17.5f / 1000.0f;  /* 17.5 mdps/digit */
            break;
        case 2:  /* 2000 dps */
        case 3:  /* 2000 dps */
            sensitivity = 70.0f / 1000.0f;  /* 70 mdps/digit */
            break;
        default:
            sensitivity = 8.75f / 1000.0f;  /* Default to 8.75 mdps/digit */
            break;
    }

    /* Convert raw data to angular rate in degrees per second (dps) and apply calibration offset */
    current_values[0] = (float)raw_data[0] * sensitivity - gyro_offset_x;
    current_values[1] = (float)raw_data[1] * sensitivity - gyro_offset_y;
    current_values[2] = (float)raw_data[2] * sensitivity - gyro_offset_z;

    /* Apply low-pass filter */
    if (!filter_initialized) {
        /* Initialize filter with first reading */
        filtered_x = current_values[0];
        filtered_y = current_values[1];
        filtered_z = current_values[2];
        filter_initialized = 1;
    } else {
        /* Apply low-pass filter: new_value = a * old_value + (1-a) * current_value */
        filtered_x = filter_strength * filtered_x + (1.0f - filter_strength) * current_values[0];
        filtered_y = filter_strength * filtered_y + (1.0f - filter_strength) * current_values[1];
        filtered_z = filter_strength * filtered_z + (1.0f - filter_strength) * current_values[2];
    }

    /* Store filtered values */
    pGyroXYZ[0] = filtered_x;
    pGyroXYZ[1] = filtered_y;
    pGyroXYZ[2] = -filtered_z;
}

/**
  * @brief  Process complete movement including gyro, shake, and jerk effects
  * @param  deltaTime: Time elapsed since last update (in seconds)
  * @param  currentTime: Current system time in milliseconds
  * @param  current_cycle: Current difficulty cycle (0-2)
  * @param  gain_multiplier: Gain multiplier based on current difficulty level
  * @param  pan_pulse: Pointer to store calculated pan servo pulse value
  * @param  tilt_pulse: Pointer to store calculated tilt servo pulse value
  * @retval None
  */
void Gyro_ProcessCompleteMovement(float deltaTime, uint32_t currentTime, uint8_t current_cycle,
                                  float gain_multiplier, uint32_t* pan_pulse, uint32_t* tilt_pulse)
{
    /* Read gyroscope data */
    Gyro_ReadXYZ(gyro_data);

    /* Update accumulated angles by integrating rotation rate */
    accumulated_angle[0] += gyro_data[0] * deltaTime;
    accumulated_angle[1] += gyro_data[1] * deltaTime;
    accumulated_angle[2] += gyro_data[2] * deltaTime;

    /* Apply deadzone to prevent minor drift */
    if (fabsf(accumulated_angle[1]) < 0.5f) accumulated_angle[1] = 0.0f;
    if (fabsf(accumulated_angle[2]) < 0.5f) accumulated_angle[2] = 0.0f;

    /* Clamp tilt angle to +/- 15 degrees */
    if (accumulated_angle[1] > 15.0f) accumulated_angle[1] = 15.0f;
    if (accumulated_angle[1] < -15.0f) accumulated_angle[1] = -15.0f;

    /* Map gyro angles to servo positions with variable gain */
    *pan_pulse = 1500 + (int)(accumulated_angle[2] * 10.0f * gain_multiplier);
    *tilt_pulse = 1500 - (int)(accumulated_angle[1] * 10.0f * gain_multiplier);

    /* ===== SHAKE LOGIC - LEVELS MADE HARDER ===== */

    /* Difficulty parameters based on cycle */
    int16_t shake_intensities[3] = {30, 45, 55};  // Increased shake for all levels
    int16_t jerk_strengths[3] = {150, 300, 350};  // Stronger jerks for all levels
    uint32_t jerk_chances[3] = {40, 35, 30};      // More frequent jerks (lower = more frequent)
    uint32_t jerk_durations[3] = {500, 450, 400}; // Quicker jerks (shorter duration)

    /* Get settings for current cycle */
    int16_t shake_intensity = shake_intensities[current_cycle];
    int16_t jerk_strength = jerk_strengths[current_cycle];
    uint32_t jerk_chance = jerk_chances[current_cycle];
    uint32_t this_jerk_duration = jerk_durations[current_cycle];

    /* Use time-based oscillation for continuous shake */
    shakePhase = (shakePhase + 1) % 100;
    float shake_factor = sinf((float)shakePhase * 0.063f) * cosf((float)shakePhase * 0.1f);

    /* Add some randomness to shake for unpredictability */
    if (shakePhase % 10 == 0) {
        /* Every 10 phases, add a random spike to the shake */
        shake_factor *= 1.5f;
    }

    int16_t shake_pan = shake_intensity * shake_factor;
    int16_t shake_tilt = shake_intensity * shake_factor * 0.7f;

    /* ===== JERK LOGIC ===== */

    /* Check if jerk is active */
    if (jerkActive) {
        /* Calculate jerk progress (0.0 - 1.0) */
        float progress = (float)Custom_ElapsedTicks(lastJerkTime) / (float)jerkDuration;

        if (progress >= 1.0f) {
            /* Jerk has completed */
            jerkActive = 0;
        } else {
            /* Apply jerk effect with easing out */
            float jerk_factor;
            if (progress < 0.2f) {
                /* Quick ramp up */
                jerk_factor = progress / 0.2f;
            } else {
                /* Gradual decay */
                jerk_factor = 1.0f - ((progress - 0.2f) / 0.8f);
            }

            /* Apply jerk to servo positions */
            *pan_pulse += jerkPanAmount * jerk_factor;
            *tilt_pulse += jerkTiltAmount * jerk_factor;
        }
    } else if (currentTime % jerk_chance == 0) {
        /* Time to start a new jerk */
        jerkActive = 1;
        lastJerkTime = currentTime;
        jerkDuration = this_jerk_duration;

        /* Add occasional diagonal jerks for more challenge */
        uint8_t jerk_direction = currentTime % 6; // Now 6 possible directions
        switch (jerk_direction) {
            case 0: // Pan left
                jerkPanAmount = -jerk_strength;
                jerkTiltAmount = 0;
                break;
            case 1: // Pan right
                jerkPanAmount = jerk_strength;
                jerkTiltAmount = 0;
                break;
            case 2: // Tilt up
                jerkPanAmount = 0;
                jerkTiltAmount = -jerk_strength;
                break;
            case 3: // Tilt down
                jerkPanAmount = 0;
                jerkTiltAmount = jerk_strength;
                break;
            case 4: // Diagonal up-right
                jerkPanAmount = jerk_strength * 0.7f;
                jerkTiltAmount = -jerk_strength * 0.7f;
                break;
            case 5: // Diagonal down-left
                jerkPanAmount = -jerk_strength * 0.7f;
                jerkTiltAmount = jerk_strength * 0.7f;
                break;
        }

        /* Level 2+ occasionally has extra strong jerks */
        if (current_cycle >= 1 && (currentTime % 100 < 20)) {
            jerkPanAmount *= 1.5f;
            jerkTiltAmount *= 1.5f;
        }
    }

    /* Apply shake on top of gyro movement */
    *pan_pulse += shake_pan;
    *tilt_pulse += shake_tilt;

    /* Limit values to safe range */
    *pan_pulse = (*pan_pulse < 1000) ? 1000 : ((*pan_pulse > 2000) ? 2000 : *pan_pulse);
    *tilt_pulse = (*tilt_pulse < 1000) ? 1000 : ((*tilt_pulse > 2000) ? 2000 : *tilt_pulse);
}

/**
  * @brief  Process gyroscope movement and calculate base servo positions (simple version)
  * @param  deltaTime: Time elapsed since last update (in seconds)
  * @param  gain_multiplier: Gain multiplier based on current difficulty level
  * @param  pan_pulse: Pointer to store calculated pan servo pulse value
  * @param  tilt_pulse: Pointer to store calculated tilt servo pulse value
  * @retval None
  */
void Gyro_ProcessMovement(float deltaTime, float gain_multiplier, uint32_t* pan_pulse, uint32_t* tilt_pulse)
{
    /* Read gyroscope data */
    Gyro_ReadXYZ(gyro_data);

    /* Update accumulated angles by integrating rotation rate */
    accumulated_angle[0] += gyro_data[0] * deltaTime;
    accumulated_angle[1] += gyro_data[1] * deltaTime;
    accumulated_angle[2] += gyro_data[2] * deltaTime;

    /* Apply deadzone to prevent minor drift */
    if (fabsf(accumulated_angle[1]) < 0.5f) accumulated_angle[1] = 0.0f;
    if (fabsf(accumulated_angle[2]) < 0.5f) accumulated_angle[2] = 0.0f;

    /* Map gyro angles to servo positions with variable gain */
    *pan_pulse = 1500 + (int)(accumulated_angle[2] * 10.0f * gain_multiplier);
    *tilt_pulse = 1500 - (int)(accumulated_angle[1] * 10.0f * gain_multiplier);
}

/**
  * @brief  Reset accumulated angles and movement effects (called when movement stops)
  * @retval None
  */
void Gyro_ResetAngles(void)
{
    accumulated_angle[0] = 0.0f;
    accumulated_angle[1] = 0.0f;
    accumulated_angle[2] = 0.0f;

    /* Reset shake and jerk variables */
    jerkActive = 0;
    shakePhase = 0;
    jerkPanAmount = 0;
    jerkTiltAmount = 0;
}

/**
  * @brief  Get current jerk status for debugging
  * @retval 1 if jerk is active, 0 if not
  */
uint8_t Gyro_IsJerkActive(void)
{
    return jerkActive;
}

/**
  * @brief  Get current accumulated angles for debugging/monitoring
  * @param  angles: Pointer to array where angles will be stored [X, Y, Z]
  * @retval None
  */
void Gyro_GetAngles(float* angles)
{
    angles[0] = accumulated_angle[0];
    angles[1] = accumulated_angle[1];
    angles[2] = accumulated_angle[2];
}

/**
  * @brief  Get current gyro rates for debugging/monitoring
  * @param  rates: Pointer to array where rates will be stored [X, Y, Z]
  * @retval None
  */
void Gyro_GetRates(float* rates)
{
    rates[0] = gyro_data[0];
    rates[1] = gyro_data[1];
    rates[2] = gyro_data[2];
}

/**
  * @brief  Calibrates the gyroscope by calculating offsets from multiple samples
  * @param  num_samples: Number of samples to use for calibration (recommended: 100-500)
  * @retval None
  */
void Gyro_Calibrate(uint16_t num_samples)
{
    float sum_x = 0.0f, sum_y = 0.0f, sum_z = 0.0f;
    float temp_readings[3];
    uint16_t i;

    /* Reset offsets before calibration */
    gyro_offset_x = 0.0f;
    gyro_offset_y = 0.0f;
    gyro_offset_z = 0.0f;

    /* Reset filter for calibration */
    filter_initialized = 0;

    /* Reset movement tracking */
    Gyro_ResetAngles();

    /* Wait for gyro to stabilize */
    Custom_Delay(100);

    /* Collect multiple samples */
    for (i = 0; i < num_samples; i++) {
        Gyro_ReadXYZ(temp_readings);
        sum_x += temp_readings[0];
        sum_y += temp_readings[1];
        sum_z += temp_readings[2];
        Custom_Delay(5); /* Short delay between readings */
    }

    /* Calculate average offset */
    gyro_offset_x = sum_x / num_samples;
    gyro_offset_y = sum_y / num_samples;
    gyro_offset_z = sum_z / num_samples;

    /* Reset filter after calibration */
    filter_initialized = 0;
}

/**
  * @brief  Set the low-pass filter strength
  * @param  strength: Filter strength (0.0-1.0)
  *         0.0 = no filtering (use raw values)
  *         1.0 = maximum filtering (very slow response, high damping)
  *         Recommended value: 0.8-0.95 for smooth movement
  * @retval None
  */
void Gyro_SetFilterStrength(float strength)
{
    /* Clamp filter strength to valid range */
    if (strength < 0.0f) strength = 0.0f;
    if (strength > 0.99f) strength = 0.99f; /* Avoid exactly 1.0 which would freeze values */

    filter_strength = strength;

    /* Reset filter when changing strength */
    filter_initialized = 0;
}
