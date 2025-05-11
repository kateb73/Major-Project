/* gyro.h */
#ifndef GYRO_H
#define GYRO_H

#include "main.h"

/* Gyroscope registers addresses */
#define GYRO_WHO_AM_I_ADDR          0x0F
#define GYRO_CTRL_REG1_ADDR         0x20
#define GYRO_CTRL_REG2_ADDR         0x21
#define GYRO_CTRL_REG3_ADDR         0x22
#define GYRO_CTRL_REG4_ADDR         0x23
#define GYRO_CTRL_REG5_ADDR         0x24
#define GYRO_OUT_X_L_ADDR           0x28
#define GYRO_OUT_X_H_ADDR           0x29
#define GYRO_OUT_Y_L_ADDR           0x2A
#define GYRO_OUT_Y_H_ADDR           0x2B
#define GYRO_OUT_Z_L_ADDR           0x2C
#define GYRO_OUT_Z_H_ADDR           0x2D

/* WHO_AM_I register possible values */
#define L3GD20_WHO_AM_I_VALUE      0xD4  /* Original L3GD20 */
#define I3G4250D_WHO_AM_I_VALUE    0xD3  /* I3G4250D variant */

/* Global variable to store WHO_AM_I value */
extern uint8_t gyro_who_am_i_value;

/* Function prototypes */
uint8_t Gyro_Init(void);
void Gyro_ReadXYZ(float* pGyroXYZ);
int16_t Gyro_ReadAxis(uint8_t reg_addr_l, uint8_t reg_addr_h);

#endif /* GYRO_H */
