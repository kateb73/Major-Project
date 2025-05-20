#ifndef GYRO_H
#define GYRO_H

#include <stdint.h>
#include <math.h>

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

/* WHO_AM_I value for different compatible devices */
#define L3GD20_WHO_AM_I_VALUE   0xD4
#define I3G4250D_WHO_AM_I_VALUE 0xD3

/* Default servo center position */
#define SERVO_CENTER_POSITION   1500

/* Pin definition for SPI CS */
#define CS_I2C_SPI_Pin GPIO_PIN_3

/* Level restarting functions */
extern volatile uint8_t level_restart_flag;
void Gyro_HandleLevelRestart(void);

/* Gyroscope core functions */
uint8_t Gyro_Init(void);
int16_t Gyro_ReadAxis(uint8_t reg_addr_l, uint8_t reg_addr_h);
void Gyro_ReadXYZ(float* pGyroXYZ);
void Gyro_Calibrate(uint16_t num_samples);
void Gyro_SetFilterStrength(float strength);

/* Shake and jerk functions */
void Gyro_InitShakeAndJerk(void);
void Gyro_UpdateShakeAndJerk(uint8_t current_cycle, uint32_t currentTime);
void Gyro_GetShakeValues(int16_t* shake_pan, int16_t* shake_tilt);
void Gyro_GetJerkValues(int16_t* jerk_pan, int16_t* jerk_tilt, float* jerk_factor);
uint8_t Gyro_IsJerkActive(void);
char Gyro_GetJerkStatusChar(void);
void Gyro_ResetShakeAndJerk(void);

/* New comprehensive processing function */
void Gyro_ProcessMotionAndUpdateServos(
    float* gyroData,
    float* angles,
    float deltaTime,
    uint32_t currentTime,
    uint32_t* pan_pulse,
    uint32_t* tilt_pulse,
    uint8_t* string_to_send
);

/* Servo control function */
void Gyro_CenterServos(void);
void Gyro_ResetAngles(float* angles);

#endif /* GYRO_H */
