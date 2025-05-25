#ifndef __GYRO_H
#define __GYRO_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f3xx.h"
#include "main.h" // Add this to access GPIO definitions

/* Device identifiers */
#define L3GD20_WHO_AM_I_VALUE      0xD4
#define I3G4250D_WHO_AM_I_VALUE    0xD3

/* Register addresses */
#define GYRO_WHO_AM_I_ADDR         0x0F
#define GYRO_CTRL_REG1_ADDR        0x20
#define GYRO_CTRL_REG2_ADDR        0x21
#define GYRO_CTRL_REG3_ADDR        0x22
#define GYRO_CTRL_REG4_ADDR        0x23
#define GYRO_CTRL_REG5_ADDR        0x24
#define GYRO_OUT_X_L_ADDR          0x28
#define GYRO_OUT_X_H_ADDR          0x29
#define GYRO_OUT_Y_L_ADDR          0x2A
#define GYRO_OUT_Y_H_ADDR          0x2B
#define GYRO_OUT_Z_L_ADDR          0x2C
#define GYRO_OUT_Z_H_ADDR          0x2D

/* Function prototypes */
uint8_t Gyro_Init(void);
int16_t Gyro_ReadAxis(uint8_t reg_addr_l, uint8_t reg_addr_h);
void Gyro_ReadXYZ(float* pGyroXYZ);

/* New calibration and filtering functions */
void Gyro_Calibrate(uint16_t num_samples);
void Gyro_SetFilterStrength(float strength);

#ifdef __cplusplus
}
#endif

#endif /* __GYRO_H */
