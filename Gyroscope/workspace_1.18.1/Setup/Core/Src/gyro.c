/* gyro.c */
#include "gyro.h"

/* External SPI handler declared in main.c */
extern SPI_HandleTypeDef hspi1; //SPI handle used for communication

/* Store the WHO_AM_I value */
uint8_t gyro_who_am_i_value = 0; //stores device ID

/**
  * @brief  Configures the gyroscope and verifies its identity
  * @retval 0 if error, 1 if successful
  */

// checks WHO_AM_I register to verify that a gyroscope is connected
// configures gyro with settings of 95 Hz data rate, 500 dps range
// returns status value (1 for success, 0 for failure)

uint8_t Gyro_Init(void)
{
  uint8_t txData[2]; //buffer for data to transmit
  uint8_t rxData = 0;  //buffer for received data
  uint8_t ctrl1 = 0x0F;  /* 0000 1111: Normal mode, XYZ enabled, 95Hz ODR */
  uint8_t ctrl4 = 0x10;  /* 0001 0000: 500 dps, continuous update, little endian */

  /* Check WHO_AM_I register */
  /* Set CS pin low to select the device */
  // verify device presence
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_RESET);

  /* Send register address with read bit set */
  txData[0] = GYRO_WHO_AM_I_ADDR | 0x80; /* Set read bit (MSB to 1) */
  HAL_SPI_Transmit(&hspi1, txData, 1, 100);

  /* Read the data from the register */
  HAL_SPI_Receive(&hspi1, &rxData, 1, 100);

  /* Store the WHO_AM_I value */
  gyro_who_am_i_value = rxData;

  /* Set CS pin high to deselect the device */
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_SET);

  /* Check if WHO_AM_I value is one of the valid values */
  if (gyro_who_am_i_value != L3GD20_WHO_AM_I_VALUE &&
      gyro_who_am_i_value != I3G4250D_WHO_AM_I_VALUE)
  {
    return 0; /* Error: incorrect WHO_AM_I value */
  }

  /* Configure CTRL_REG1 (data rate, power mode, axes enable) */
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_RESET); //selecting device
  txData[0] = GYRO_CTRL_REG1_ADDR; //register address (no read bit needed for write)
  txData[1] = ctrl1; //data to write
  HAL_SPI_Transmit(&hspi1, txData, 2, 100); //send address and data
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_SET); //deselect device

  /* Configure CTRL_REG4 */
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_RESET);
  txData[0] = GYRO_CTRL_REG4_ADDR;
  txData[1] = ctrl4;
  HAL_SPI_Transmit(&hspi1, txData, 2, 100);
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_SET);

  return 1; /* Success */
}

/**
  * @brief  Reads raw data from a register
  * @param  reg_addr_l: address of the low byte register
  * @param  reg_addr_h: address of the high byte register
  * @retval 16-bit signed value read from the registers
  */

// reads raw data from a specific axis of the gyro
// combines hte low and high bytes to form a 16-bit signed values
int16_t Gyro_ReadAxis(uint8_t reg_addr_l, uint8_t reg_addr_h)
{
  uint8_t txData;
  uint8_t rxData[2];
  int16_t raw_value;

  /* Read low byte */
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_RESET);

  txData = reg_addr_l | 0x80;  /* Set read bit (MSB to 1) */
  HAL_SPI_Transmit(&hspi1, &txData, 1, 100);
  HAL_SPI_Receive(&hspi1, &rxData[0], 1, 100);

  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_SET);

  /* Read high byte */
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_RESET);

  txData = reg_addr_h | 0x80;  /* Set read bit (MSB to 1) */
  HAL_SPI_Transmit(&hspi1, &txData, 1, 100);
  HAL_SPI_Receive(&hspi1, &rxData[1], 1, 100);

  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_SET);

  /* Combine high and low bytes */
  raw_value = (int16_t)((rxData[1] << 8) | rxData[0]);

  return raw_value;
}

/**
  * @brief  Reads angular rate data from all three axes
  * @param  pGyroXYZ: pointer to array where the three angular rate values will be stored (in dps)
  * @retval None
  */

// reads data from axes x y and z
// converts raw values to angular rates in degrees per second
void Gyro_ReadXYZ(float* pGyroXYZ)
{
  int16_t raw_data[3];
  float sensitivity;

  /* Read raw data from all three axes */
  raw_data[0] = Gyro_ReadAxis(GYRO_OUT_X_L_ADDR, GYRO_OUT_X_H_ADDR);
  raw_data[1] = Gyro_ReadAxis(GYRO_OUT_Y_L_ADDR, GYRO_OUT_Y_H_ADDR);
  raw_data[2] = Gyro_ReadAxis(GYRO_OUT_Z_L_ADDR, GYRO_OUT_Z_H_ADDR);

  /* Check CTRL_REG4 to determine the sensitivity based on full scale selection */
  uint8_t txData, rxData, full_scale;

  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_RESET);

  txData = GYRO_CTRL_REG4_ADDR | 0x80;  /* Set read bit (MSB to 1) */
  HAL_SPI_Transmit(&hspi1, &txData, 1, 100);
  HAL_SPI_Receive(&hspi1, &rxData, 1, 100);

  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_SET);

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

  /* Convert raw data to angular rate in degrees per second (dps) */
  pGyroXYZ[0] = (float)raw_data[0] * sensitivity;
  pGyroXYZ[1] = (float)raw_data[1] * sensitivity;
  pGyroXYZ[2] = (float)raw_data[2] * sensitivity;
}
