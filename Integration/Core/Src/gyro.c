#include "gyro.h"
#include "timer.h"  // For Custom_Delay function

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
    pGyroXYZ[2] = filtered_z;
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
