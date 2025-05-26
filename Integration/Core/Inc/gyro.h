#ifndef GYRO_H
#define GYRO_H

#include "stm32f3xx_hal.h"
#include <stdint.h>

/* Gyroscope register addresses */
#define GYRO_WHO_AM_I_ADDR      0x0F
#define GYRO_CTRL_REG1_ADDR     0x20
#define GYRO_CTRL_REG4_ADDR     0x23
#define GYRO_OUT_X_L_ADDR       0x28
#define GYRO_OUT_X_H_ADDR       0x29
#define GYRO_OUT_Y_L_ADDR       0x2A
#define GYRO_OUT_Y_H_ADDR       0x2B
#define GYRO_OUT_Z_L_ADDR       0x2C
#define GYRO_OUT_Z_H_ADDR       0x2D

/* WHO_AM_I values for different gyroscope models */
#define L3GD20_WHO_AM_I_VALUE   0xD4
#define I3G4250D_WHO_AM_I_VALUE 0xD3

/* GPIO pin definition for SPI chip select */
#define CS_I2C_SPI_Pin          GPIO_PIN_3

/* External variable declaration */
extern uint8_t gyro_who_am_i_value;

/* Function prototypes */

/* Basic gyroscope functions */
uint8_t Gyro_Init(void);
void Gyro_ReadXYZ(float* pGyroXYZ);
void Gyro_Calibrate(uint16_t num_samples);
void Gyro_SetFilterStrength(float strength);

/* Movement processing functions */
void Gyro_ProcessMovement(float deltaTime, float gain_multiplier, uint32_t* pan_pulse, uint32_t* tilt_pulse);
void Gyro_ProcessCompleteMovement(float deltaTime, uint32_t currentTime, uint8_t current_cycle,
                                  float gain_multiplier, uint32_t* pan_pulse, uint32_t* tilt_pulse);
void Gyro_ResetAngles(void);

/* Monitoring/debugging functions */
void Gyro_GetAngles(float* angles);
void Gyro_GetRates(float* rates);
uint8_t Gyro_IsJerkActive(void);

/* Internal helper functions */
int16_t Gyro_ReadAxis(uint8_t reg_addr_l, uint8_t reg_addr_h);

#endif /* GYRO_H */
