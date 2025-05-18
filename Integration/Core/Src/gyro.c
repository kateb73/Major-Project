#include "gyro.h"
#include "timer.h"  // For Custom_Delay and timer functions

/* External SPI handler declared in main.c */
extern SPI_HandleTypeDef hspi1;
extern TIM_HandleTypeDef htim2;
//extern UART_PORT_t USART1_PORT;

/* Store the WHO_AM_I value */
uint8_t gyro_who_am_i_value = 0;

/* Calibration offsets */
static float gyro_offset_x = 0.0f;
static float gyro_offset_y = 0.0f;
static float gyro_offset_z = 0.0f;

/* Filter variables */
static float filtered_x = 0.0f;
static float filtered_y = 0.0f;
static float filtered_z = 0.0f;
static float filter_strength = 0.8f;
static uint8_t filter_initialized = 0;

/* Shake and jerk variables */
static uint32_t last_jerk_time = 0;
static uint32_t jerk_duration = 0;
static int16_t jerk_pan_amount = 0;
static int16_t jerk_tilt_amount = 0;
static uint8_t jerk_active = 0;
static uint8_t shake_phase = 0;

// INTENSITIES OF SHAKE AND JERK
static const int16_t shake_intensities[3] = {45, 60, 80};
static const int16_t jerk_strengths[3] = {150, 300, 450};
static const uint32_t jerk_chances[3] = {40, 25, 15};
static const uint32_t jerk_durations[3] = {500, 350, 250};

/* Keep original gyro functions as they are... */
uint8_t Gyro_Init(void)
{
    /* Original Gyro_Init implementation */
    uint8_t txData[2]; //buffer for data to transmit
    uint8_t rxData = 0;  //buffer for received data
    uint8_t ctrl1 = 0x0F;  /* 0000 1111: Normal mode, XYZ enabled, 95Hz ODR */
    uint8_t ctrl4 = 0x10;  /* 0001 0000: 500 dps, continuous update, little endian */

    /* Check WHO_AM_I register */
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_RESET); // Fixed port to GPIOE

    /* Send register address with read bit set */
    txData[0] = GYRO_WHO_AM_I_ADDR | 0x80; /* Set read bit (MSB to 1) */
    HAL_SPI_Transmit(&hspi1, txData, 1, 100);

    /* Read the data from the register */
    HAL_SPI_Receive(&hspi1, &rxData, 1, 100);

    /* Store the WHO_AM_I value */
    gyro_who_am_i_value = rxData;

    /* Set CS pin high to deselect the device */
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_SET); // Fixed port to GPIOE

    /* Check if WHO_AM_I value is one of the valid values */
    if (gyro_who_am_i_value != L3GD20_WHO_AM_I_VALUE &&
        gyro_who_am_i_value != I3G4250D_WHO_AM_I_VALUE)
    {
        return 0; /* Error: incorrect WHO_AM_I value */
    }

    /* Configure CTRL_REG1 (data rate, power mode, axes enable) */
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_RESET); // Fixed port to GPIOE
    txData[0] = GYRO_CTRL_REG1_ADDR;
    txData[1] = ctrl1;
    HAL_SPI_Transmit(&hspi1, txData, 2, 100);
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_SET); // Fixed port to GPIOE

    /* Configure CTRL_REG4 */
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_RESET); // Fixed port to GPIOE
    txData[0] = GYRO_CTRL_REG4_ADDR;
    txData[1] = ctrl4;
    HAL_SPI_Transmit(&hspi1, txData, 2, 100);
    HAL_GPIO_WritePin(GPIOE, CS_I2C_SPI_Pin, GPIO_PIN_SET); // Fixed port to GPIOE

    /* Reset filter variables */
    filtered_x = 0.0f;
    filtered_y = 0.0f; // Fixed typo
    filtered_z = 0.0f;
    filter_initialized = 0;

    return 1; /* Success */
}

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
    pGyroXYZ[2] = filtered_z;
}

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

void Gyro_SetFilterStrength(float strength)
{
    /* Clamp filter strength to valid range */
    if (strength < 0.0f) strength = 0.0f;
    if (strength > 0.99f) strength = 0.99f; /* Avoid exactly 1.0 which would freeze values */

    filter_strength = strength;

    /* Reset filter when changing strength */
    filter_initialized = 0;
}

/**
  * @brief  Initialize shake and jerk variables
  * @retval None
  */
void Gyro_InitShakeAndJerk(void)
{
    last_jerk_time = 0;
    jerk_duration = 0;
    jerk_pan_amount = 0;
    jerk_tilt_amount = 0;
    jerk_active = 0;
    shake_phase = 0;
}

/**
  * @brief  Update shake and jerk states based on current cycle and time
  * @param  current_cycle: Current difficulty cycle (0-2)
  * @param  currentTime: Current system time
  * @retval None
  */
void Gyro_UpdateShakeAndJerk(uint8_t current_cycle, uint32_t currentTime)
{
    /* Ensure cycle is within bounds */
    if (current_cycle >= 3) {
        current_cycle = 2;
    }

    /* Get settings for current cycle */
    int16_t jerk_strength = jerk_strengths[current_cycle];
    uint32_t jerk_chance = jerk_chances[current_cycle];
    uint32_t this_jerk_duration = jerk_durations[current_cycle];

    /* Update shake phase */
    shake_phase = (shake_phase + 1) % 100;

    /* Check if jerk is active */
    if (jerk_active) {
        /* Calculate jerk progress (0.0 - 1.0) */
        float progress = (float)Custom_ElapsedTicks(last_jerk_time) / (float)jerk_duration;

        if (progress >= 1.0f) {
            /* Jerk has completed */
            jerk_active = 0;
        }
    }
    else if (currentTime % jerk_chance == 0) {
        /* Time to start a new jerk */
        jerk_active = 1;
        last_jerk_time = currentTime;
        jerk_duration = this_jerk_duration;

        /* Add occasional diagonal jerks for more challenge */
        uint8_t jerk_direction = currentTime % 6; // 6 possible directions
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
                jerk_pan_amount = jerk_strength * 0.7f;
                jerk_tilt_amount = -jerk_strength * 0.7f;
                break;
            case 5: // Diagonal down-left
                jerk_pan_amount = -jerk_strength * 0.7f;
                jerk_tilt_amount = jerk_strength * 0.7f;
                break;
        }

        /* Level 2+ occasionally has extra strong jerks */
        if (current_cycle >= 1 && (currentTime % 100 < 20)) {
            jerk_pan_amount *= 1.5f;
            jerk_tilt_amount *= 1.5f;
        }
    }
}

/**
  * @brief  Get current shake values to apply to servos
  * @param  shake_pan: Pointer to store shake pan value
  * @param  shake_tilt: Pointer to store shake tilt value
  * @retval None
  */
void Gyro_GetShakeValues(int16_t* shake_pan, int16_t* shake_tilt)
{
    uint8_t current_cycle = Timer_GetCycleCount();

    /* Ensure cycle is within bounds */
    if (current_cycle >= 3) current_cycle = 2;

    /* Get shake intensity for current cycle */
    int16_t shake_intensity = shake_intensities[current_cycle];

    /* Calculate shake factor using sine/cosine pattern */
    float shake_factor = sinf((float)shake_phase * 0.063f) * cosf((float)shake_phase * 0.1f);

    /* Add randomness to shake */
    if (shake_phase % 10 == 0) {
        /* Every 10 phases, add a random spike to the shake */
        shake_factor *= 1.5f;
    }

    /* Set output values */
    *shake_pan = shake_intensity * shake_factor;
    *shake_tilt = shake_intensity * shake_factor * 0.7f;
}

/**
  * @brief  Get current jerk values to apply to servos
  * @param  jerk_pan: Pointer to store jerk pan amount
  * @param  jerk_tilt: Pointer to store jerk tilt amount
  * @param  jerk_factor: Pointer to store jerk factor (0.0-1.0)
  * @retval None
  */
void Gyro_GetJerkValues(int16_t* jerk_pan, int16_t* jerk_tilt, float* jerk_factor)
{
    *jerk_pan = jerk_pan_amount;
    *jerk_tilt = jerk_tilt_amount;
    *jerk_factor = 0.0f;

    if (jerk_active) {
        /* Calculate jerk progress (0.0 - 1.0) */
        float progress = (float)Custom_ElapsedTicks(last_jerk_time) / (float)jerk_duration;

        if (progress < 1.0f) {
            /* Apply jerk effect with easing */
            if (progress < 0.2f) {
                /* Quick ramp up */
                *jerk_factor = progress / 0.2f;
            } else {
                /* Gradual decay */
                *jerk_factor = 1.0f - ((progress - 0.2f) / 0.8f);
            }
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
  * @brief  Get character representing jerk status for display
  * @retval 'J' if jerk is active, '-' if not
  */
char Gyro_GetJerkStatusChar(void)
{
    return jerk_active ? 'J' : '-';
}

/**
  * @brief  Reset shake and jerk states
  * @retval None
  */
void Gyro_ResetShakeAndJerk(void)
{
    jerk_active = 0;
    shake_phase = 0;
}

/**
  * @brief  Process gyro data, calculate angles, apply shake and jerk effects, and update servos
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
    /* Update angle by integrating rotation rate */
    angles[0] += gyroData[0] * deltaTime;
    angles[1] += gyroData[1] * deltaTime;
    angles[2] += gyroData[2] * deltaTime;

    /* Apply deadzone to prevent minor drift */
    if (fabsf(angles[1]) < 0.5f) angles[1] = 0.0f;
    if (fabsf(angles[2]) < 0.5f) angles[2] = 0.0f;

    /* Get current cycle */
    uint8_t current_cycle = Timer_GetCycleCount();

    /* Get current dynamic gain based on cycle */
    float current_gain = Timer_GetCurrentGain();
    float gain_multiplier = 1.0f + current_gain;

    /* Map gyro angles to servo positions with variable gain */
    *pan_pulse = SERVO_CENTER_POSITION + (int)(angles[2] * 10.0f * gain_multiplier);
    *tilt_pulse = SERVO_CENTER_POSITION - (int)(angles[1] * 10.0f * gain_multiplier);

    /* Update the shake and jerk state machine */
    Gyro_UpdateShakeAndJerk(current_cycle, currentTime);

    /* Get shake values */
    int16_t shake_pan, shake_tilt;
    Gyro_GetShakeValues(&shake_pan, &shake_tilt);

    /* Apply shake to servo positions */
    *pan_pulse += shake_pan;
    *tilt_pulse += shake_tilt;

    /* Get and apply jerk values if active */
    int16_t jerk_pan, jerk_tilt;
    float jerk_factor;
    Gyro_GetJerkValues(&jerk_pan, &jerk_tilt, &jerk_factor);

    if (Gyro_IsJerkActive()) {
        *pan_pulse += jerk_pan * jerk_factor;
        *tilt_pulse += jerk_tilt * jerk_factor;
    }

    /* Limit values to safe range */
    *pan_pulse = (*pan_pulse < 1000) ? 1000 : ((*pan_pulse > 2000) ? 2000 : *pan_pulse);
    *tilt_pulse = (*tilt_pulse < 1000) ? 1000 : ((*tilt_pulse > 2000) ? 2000 : *tilt_pulse);

    /* Update PWM values */
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, *pan_pulse);
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, *tilt_pulse);

    /* Prepare debug string if buffer is provided */
    if (string_to_send != NULL) {
        /* Get current cycle and convert gain to percentage for display */
        int16_t gain_pct = (int16_t)(current_gain * 100);

        sprintf((char*)string_to_send, "Cyc:%d G:%d%% S:%d %c P:%lu T:%lu\r\n",
                current_cycle + 1, gain_pct, shake_pan, Gyro_GetJerkStatusChar(),
                *pan_pulse, *tilt_pulse);

        /* Output to UART */
        //SerialOutputString(string_to_send, &USART1_PORT);
    }
}

/**
  * @brief  Center the servos at default position
  * @retval None
  */
void Gyro_CenterServos(void)
{
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, SERVO_CENTER_POSITION);
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, SERVO_CENTER_POSITION);
}

/**
  * @brief  Reset angle accumulation to zero
  * @param  angles: Array of angles to reset
  * @retval None
  */
void Gyro_ResetAngles(float* angles)
{
    if (angles != NULL) {
        angles[0] = 0.0f;
        angles[1] = 0.0f;
        angles[2] = 0.0f;
    }
}
