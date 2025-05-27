#include "gyro.h"
#include "timer.h"  // For Custom_Delay function
#include <math.h>   // For fabsf function

/* External SPI handler declared in main.c */
extern SPI_HandleTypeDef hspi1; // SPI1 handle used for gyroscope communication

/* Device identification storage */
uint8_t gyro_who_am_i_value = 0; // Stores gyroscope device ID (0xD4 for L3GD20, 0xD3 for I3G4250D)

/* Calibration offset variables - compensate for gyroscope bias/drift */
static float gyro_offset_x = 0.0f; // X-axis (roll) bias compensation in deg/s
static float gyro_offset_y = 0.0f; // Y-axis (pitch) bias compensation in deg/s
static float gyro_offset_z = 0.0f; // Z-axis (yaw) bias compensation in deg/s

/* Low-pass digital filter variables - smooth noisy gyroscope readings */
static float filtered_x = 0.0f;           // Filtered X-axis angular rate in deg/s
static float filtered_y = 0.0f;           // Filtered Y-axis angular rate in deg/s
static float filtered_z = 0.0f;           // Filtered Z-axis angular rate in deg/s
static float filter_strength = 0.8f;      // Filter coefficient (0.0-1.0, higher = more filtering)
static uint8_t filter_initialized = 0;    // Flag: 1 = filter seeded with initial values

/* Movement tracking variables - integrate angular rates to get orientation */
static float gyro_data[3] = {0};          // Current angular rates [X,Y,Z] in degrees/second
static float accumulated_angle[3] = {0};  // Integrated angles [X,Y,Z] in degrees from start position

/* Shake and jerk effect variables - add game difficulty through disturbances */
static uint32_t lastJerkTime = 0;         // Timestamp when current jerk effect started
static uint32_t jerkDuration = 0;         // How long current jerk effect should last (ms)
static int16_t jerkPanAmount = 0;         // Horizontal jerk displacement in servo units
static int16_t jerkTiltAmount = 0;        // Vertical jerk displacement in servo units
static uint8_t jerkActive = 0;            // Flag: 1 = jerk effect currently active
static uint8_t shakePhase = 0;            // Continuous shake oscillation phase counter (0-99)

/**
  * @brief  Initialize and configure the gyroscope sensor via SPI
  * @details Performs complete gyroscope setup sequence:
  *          1. Reads WHO_AM_I register to verify device identity
  *          2. Configures CTRL_REG1 for normal mode, all axes enabled, 95Hz data rate
  *          3. Configures CTRL_REG4 for 500 dps range, little endian format
  *          4. Resets all filter and movement tracking variables
  *
  *          Supported devices: L3GD20 (WHO_AM_I = 0xD4), I3G4250D (WHO_AM_I = 0xD3)
  *          SPI Configuration: Uses hspi1 with PE3 as chip select (active low)
  *
  * @param  None
  * @retval 0 if initialization failed (wrong device ID), 1 if successful
  * @note   Must be called once during system startup before using other gyro functions
  * @note   Assumes SPI1 and GPIO PE3 are already configured by HAL initialization
  */
uint8_t Gyro_Init(void)
{
    uint8_t txData[2];    // Buffer for SPI transmit data
    uint8_t rxData = 0;   // Buffer for SPI receive data
    uint8_t ctrl1 = 0x0F; // CTRL_REG1: 0000 1111 = Normal mode, XYZ enabled, 95Hz ODR
    uint8_t ctrl4 = 0x10; // CTRL_REG4: 0001 0000 = 500 dps scale, continuous update, little endian

    /* === DEVICE IDENTIFICATION === */
    /* Read WHO_AM_I register to verify gyroscope identity */
    GPIOE->BSRR = GPIO_BSRR_BR_3; // Set PE3 (CS_I2C_SPI_Pin) LOW to select device

    /* Send WHO_AM_I register address with read bit set */
    txData[0] = GYRO_WHO_AM_I_ADDR | 0x80; // 0x8F = read WHO_AM_I (0x0F + read bit)
    HAL_SPI_Transmit(&hspi1, txData, 1, 100);

    /* Read the device ID from WHO_AM_I register */
    HAL_SPI_Receive(&hspi1, &rxData, 1, 100);

    /* Store the WHO_AM_I value for debugging/verification */
    gyro_who_am_i_value = rxData;

    /* Deselect device by setting CS pin high */
    GPIOE->BSRR = GPIO_BSRR_BS_3; // Set PE3 (CS_I2C_SPI_Pin) HIGH

    /* Verify device identity - must match known gyroscope models */
    if (gyro_who_am_i_value != L3GD20_WHO_AM_I_VALUE &&      // 0xD4
        gyro_who_am_i_value != I3G4250D_WHO_AM_I_VALUE)      // 0xD3
    {
        return 0; // ERROR: Unknown device or communication failure
    }

    /* === GYROSCOPE CONFIGURATION === */
    /* Configure CTRL_REG1: Power mode, data rate, and axes enable */
    GPIOE->BSRR = GPIO_BSRR_BR_3; // Select device (CS low)
    txData[0] = GYRO_CTRL_REG1_ADDR; // 0x20
    txData[1] = ctrl1;               // 0x0F = Normal mode, XYZ on, 95Hz
    HAL_SPI_Transmit(&hspi1, txData, 2, 100);
    GPIOE->BSRR = GPIO_BSRR_BS_3;   // Deselect device (CS high)

    /* Configure CTRL_REG4: Full scale range and data format */
    GPIOE->BSRR = GPIO_BSRR_BR_3; // Select device (CS low)
    txData[0] = GYRO_CTRL_REG4_ADDR; // 0x23
    txData[1] = ctrl4;               // 0x10 = 500 dps, continuous, little endian
    HAL_SPI_Transmit(&hspi1, txData, 2, 100);
    GPIOE->BSRR = GPIO_BSRR_BS_3;   // Deselect device (CS high)

    /* === RESET SOFTWARE STATE === */
    /* Initialize filter variables to clean state */
    filtered_x = 0.0f;
    filtered_y = 0.0f;
    filtered_z = 0.0f;
    filter_initialized = 0; // Filter will be seeded on first reading

    /* Reset movement tracking to origin */
    Gyro_ResetAngles();

    return 1; // SUCCESS: Gyroscope initialized and configured
}

/**
  * @brief  Read 16-bit signed value from two consecutive gyroscope registers
  * @details Low-level SPI function to read angular rate data from gyroscope.
  *          Performs two separate SPI transactions to read low and high bytes,
  *          then combines them into a 16-bit signed integer. Each transaction
  *          requires separate chip select assertion.
  *
  * @param  reg_addr_l: Address of low byte register (e.g., GYRO_OUT_X_L_ADDR = 0x28)
  * @param  reg_addr_h: Address of high byte register (e.g., GYRO_OUT_X_H_ADDR = 0x29)
  * @retval 16-bit signed raw gyroscope value (-32768 to +32767)
  * @note   Read bit (0x80) is automatically added to register addresses
  * @note   Little endian format: [7:0] = low byte, [15:8] = high byte
  */
int16_t Gyro_ReadAxis(uint8_t reg_addr_l, uint8_t reg_addr_h)
{
    uint8_t txData;       // SPI transmit buffer
    uint8_t rxData[2];    // SPI receive buffer for low and high bytes
    int16_t raw_value;    // Combined 16-bit result

    /* === READ LOW BYTE === */
    GPIOE->BSRR = GPIO_BSRR_BR_3;  // Assert CS (set PE3 low)

    txData = reg_addr_l | 0x80;     // Add read bit to low register address
    HAL_SPI_Transmit(&hspi1, &txData, 1, 100);        // Send register address
    HAL_SPI_Receive(&hspi1, &rxData[0], 1, 100);      // Receive low byte

    GPIOE->BSRR = GPIO_BSRR_BS_3;  // Deassert CS (set PE3 high)

    /* === READ HIGH BYTE === */
    GPIOE->BSRR = GPIO_BSRR_BR_3;  // Assert CS (set PE3 low)

    txData = reg_addr_h | 0x80;     // Add read bit to high register address
    HAL_SPI_Transmit(&hspi1, &txData, 1, 100);        // Send register address
    HAL_SPI_Receive(&hspi1, &rxData[1], 1, 100);      // Receive high byte

    GPIOE->BSRR = GPIO_BSRR_BS_3;  // Deassert CS (set PE3 high)

    /* === COMBINE BYTES === */
    /* Little endian format: high byte in upper 8 bits, low byte in lower 8 bits */
    raw_value = (int16_t)((rxData[1] << 8) | rxData[0]);

    return raw_value;
}

/**
  * @brief  Read all three gyroscope axes and convert to calibrated, filtered angular rates
  * @details Complete gyroscope data acquisition pipeline:
  *          1. Read raw 16-bit values from all three axes (X, Y, Z)
  *          2. Determine sensitivity based on CTRL_REG4 full scale setting
  *          3. Convert raw values to degrees/second using sensitivity
  *          4. Apply calibration offsets to remove bias
  *          5. Apply low-pass digital filter to reduce noise
  *          6. Store results in output array
  *
  *          Sensitivity values:
  *          - 250 dps: 8.75 mdps/LSB
  *          - 500 dps: 17.5 mdps/LSB
  *          - 2000 dps: 70.0 mdps/LSB
  *
  * @param  pGyroXYZ: Pointer to 3-element float array for output [X, Y, Z] in deg/s
  * @retval None (results returned via pGyroXYZ array)
  * @note   Z-axis is negated in output for coordinate system compatibility
  * @note   Filter is automatically initialized on first call
  * @note   Calibration offsets are applied before filtering
  */
void Gyro_ReadXYZ(float* pGyroXYZ)
{
    int16_t raw_data[3];      // Raw 16-bit values from gyroscope registers
    float sensitivity;        // Conversion factor from LSB to deg/s
    float current_values[3];  // Calibrated values before filtering

    /* === READ RAW DATA FROM ALL AXES === */
    raw_data[0] = Gyro_ReadAxis(GYRO_OUT_X_L_ADDR, GYRO_OUT_X_H_ADDR); // X-axis (roll)
    raw_data[1] = Gyro_ReadAxis(GYRO_OUT_Y_L_ADDR, GYRO_OUT_Y_H_ADDR); // Y-axis (pitch)
    raw_data[2] = Gyro_ReadAxis(GYRO_OUT_Z_L_ADDR, GYRO_OUT_Z_H_ADDR); // Z-axis (yaw)

    /* === DETERMINE SENSITIVITY FROM CONFIGURATION === */
    /* Read CTRL_REG4 to check current full scale range setting */
    uint8_t txData, rxData, full_scale;

    GPIOE->BSRR = GPIO_BSRR_BR_3; // Assert CS (set PE3 low)

    txData = GYRO_CTRL_REG4_ADDR | 0x80;  // Read CTRL_REG4 (0x23)
    HAL_SPI_Transmit(&hspi1, &txData, 1, 100);
    HAL_SPI_Receive(&hspi1, &rxData, 1, 100);

    GPIOE->BSRR = GPIO_BSRR_BS_3; // Deassert CS (set PE3 high)

    /* Extract full scale bits [5:4] from CTRL_REG4 */
    full_scale = (rxData >> 4) & 0x03;

    /* Map full scale setting to sensitivity value */
    switch(full_scale)
    {
        case 0:  /* 250 dps full scale */
            sensitivity = 8.75f / 1000.0f;  // 8.75 mdps/digit = 0.00875 dps/digit
            break;
        case 1:  /* 500 dps full scale */
            sensitivity = 17.5f / 1000.0f;  // 17.5 mdps/digit = 0.0175 dps/digit
            break;
        case 2:  /* 2000 dps full scale */
        case 3:  /* 2000 dps full scale (duplicate) */
            sensitivity = 70.0f / 1000.0f;  // 70 mdps/digit = 0.07 dps/digit
            break;
        default:
            sensitivity = 8.75f / 1000.0f;  // Default to most sensitive range
            break;
    }

    /* === CONVERT TO PHYSICAL UNITS AND APPLY CALIBRATION === */
    /* Convert raw ADC counts to deg/s and subtract bias offsets */
    current_values[0] = (float)raw_data[0] * sensitivity - gyro_offset_x;
    current_values[1] = (float)raw_data[1] * sensitivity - gyro_offset_y;
    current_values[2] = (float)raw_data[2] * sensitivity - gyro_offset_z;

    /* === APPLY LOW-PASS DIGITAL FILTER === */
    if (!filter_initialized) {
        /* First reading: initialize filter state with current values */
        filtered_x = current_values[0];
        filtered_y = current_values[1];
        filtered_z = current_values[2];
        filter_initialized = 1;
    } else {
        /* Apply exponential moving average filter */
        /* Formula: filtered = α * old_filtered + (1-α) * new_sample */
        /* Higher α = more filtering (slower response, less noise) */
        filtered_x = filter_strength * filtered_x + (1.0f - filter_strength) * current_values[0];
        filtered_y = filter_strength * filtered_y + (1.0f - filter_strength) * current_values[1];
        filtered_z = filter_strength * filtered_z + (1.0f - filter_strength) * current_values[2];
    }

    /* === OUTPUT FINAL RESULTS === */
    /* Store filtered, calibrated angular rates in output array */
    pGyroXYZ[0] = filtered_x;   // X-axis (roll) in deg/s
    pGyroXYZ[1] = filtered_y;   // Y-axis (pitch) in deg/s
    pGyroXYZ[2] = -filtered_z;  // Z-axis (yaw) in deg/s - NEGATED for coordinate system
}

/**
  * @brief  Complete movement processing with gyro integration, shake effects, and jerk disturbances
  * @details Advanced movement processing pipeline for game challenge system:
  *          1. Read and integrate gyroscope data to track orientation
  *          2. Apply deadzones to prevent minor drift accumulation
  *          3. Clamp tilt angle to safe mechanical limits (±15°)
  *          4. Convert angles to servo pulse widths with gain scaling
  *          5. Add continuous shake effects based on difficulty level
  *          6. Add random jerk disturbances with progressive intensity
  *          7. Clamp final outputs to safe servo range (1000-2000μs)
  *
  *          Difficulty progression (by cycle):
  *          - Cycle 0: Shake 30, Jerk 150, Chance 1/40, Duration 500ms
  *          - Cycle 1: Shake 45, Jerk 300, Chance 1/25, Duration 350ms
  *          - Cycle 2: Shake 65, Jerk 450, Chance 1/15, Duration 250ms
  *
  * @param  deltaTime: Frame time in seconds (typically 0.02s for 50Hz)
  * @param  currentTime: System timestamp in milliseconds (for jerk timing)
  * @param  current_cycle: Difficulty level (0=easy, 1=medium, 2=hard)
  * @param  gain_multiplier: Sensitivity multiplier (1.0-1.6 typical range)
  * @param  pan_pulse: Output pointer for horizontal servo pulse width (1000-2000μs)
  * @param  tilt_pulse: Output pointer for vertical servo pulse width (1000-2000μs)
  * @retval None (results returned via pan_pulse and tilt_pulse pointers)
  * @note   Call this every control loop iteration (typically 50Hz)
  * @note   Jerk effects use deterministic pseudo-random timing for reproducibility
  */
void Gyro_ProcessCompleteMovement(float deltaTime, uint32_t currentTime, uint8_t current_cycle,
                                  float gain_multiplier, uint32_t* pan_pulse, uint32_t* tilt_pulse)
{
    /* === GYROSCOPE DATA ACQUISITION === */
    /* Read current angular rates from gyroscope */
    Gyro_ReadXYZ(gyro_data);

    /* === NUMERICAL INTEGRATION === */
    /* Integrate angular rates to get absolute orientation angles */
    /* Euler integration: angle = angle + rate * deltaTime */
    accumulated_angle[0] += gyro_data[0] * deltaTime; // Roll angle (X-axis)
    accumulated_angle[1] += gyro_data[1] * deltaTime; // Pitch angle (Y-axis)
    accumulated_angle[2] += gyro_data[2] * deltaTime; // Yaw angle (Z-axis)

    /* === DEADZONE APPLICATION === */
    /* Prevent small drift from accumulating over time */
    if (fabsf(accumulated_angle[1]) < 0.5f) accumulated_angle[1] = 0.0f; // Pitch deadzone
    if (fabsf(accumulated_angle[2]) < 0.5f) accumulated_angle[2] = 0.0f; // Yaw deadzone

    /* === MECHANICAL SAFETY LIMITS === */
    /* Clamp tilt angle to prevent servo damage or mechanical binding */
    if (accumulated_angle[1] > 15.0f) accumulated_angle[1] = 15.0f;   // Max tilt up
    if (accumulated_angle[1] < -15.0f) accumulated_angle[1] = -15.0f; // Max tilt down

    /* === BASE SERVO CALCULATION === */
    /* Convert angles to servo pulse widths with gain scaling */
    /* 1500μs = center position, ±10 units per degree * gain_multiplier */
    *pan_pulse = 1500 + (int)(accumulated_angle[2] * 10.0f * gain_multiplier);  // Yaw → Pan
    *tilt_pulse = 1500 - (int)(accumulated_angle[1] * 10.0f * gain_multiplier); // Pitch → Tilt (inverted)

    /* === DIFFICULTY PARAMETER TABLES === */
    /* Progressive difficulty settings for each cycle */
    int16_t shake_intensities[3] = {30, 45, 65};      // Base shake amplitude
    int16_t jerk_strengths[3] = {150, 300, 450};      // Peak jerk displacement
    uint32_t jerk_chances[3] = {40, 25, 15};          // Jerk probability (lower = more frequent)
    uint32_t jerk_durations[3] = {500, 350, 250};     // Jerk effect duration in ms

    /* Extract parameters for current difficulty cycle */
    int16_t shake_intensity = shake_intensities[current_cycle];
    int16_t jerk_strength = jerk_strengths[current_cycle];
    uint32_t jerk_chance = jerk_chances[current_cycle];
    uint32_t this_jerk_duration = jerk_durations[current_cycle];

    /* === CONTINUOUS SHAKE GENERATION === */
    /* Create smooth, unpredictable oscillations using trigonometric functions */
    shakePhase = (shakePhase + 1) % 100; // Circular phase counter (0-99)

    /* Combine two sine waves at different frequencies for complex motion */
    float shake_factor = sinf((float)shakePhase * 0.063f) * cosf((float)shakePhase * 0.1f);

    /* Add occasional random spikes to break predictable patterns */
    if (shakePhase % 10 == 0) {
        /* Every 10 phases (~200ms), add a random spike to the shake */
        shake_factor *= 1.5f; // 50% amplitude boost
    }

    /* Calculate shake displacements for both axes */
    int16_t shake_pan = shake_intensity * shake_factor;        // Full shake on pan axis
    int16_t shake_tilt = shake_intensity * shake_factor * 0.7f; // Reduced shake on tilt axis

    /* === RANDOM JERK DISTURBANCE SYSTEM === */
    /* Check if jerk effect is currently active */
    if (jerkActive) {
        /* Calculate jerk progress from 0.0 (start) to 1.0 (end) */
        float progress = (float)Custom_ElapsedTicks(lastJerkTime) / (float)jerkDuration;

        if (progress >= 1.0f) {
            /* Jerk duration expired - deactivate effect */
            jerkActive = 0;
        } else {
            /* Apply jerk effect with non-linear easing curve */
            float jerk_factor;
            if (progress < 0.2f) {
                /* First 20%: Quick ramp up for sharp impact */
                jerk_factor = progress / 0.2f;
            } else {
                /* Remaining 80%: Gradual decay for smooth recovery */
                jerk_factor = 1.0f - ((progress - 0.2f) / 0.8f);
            }

            /* Apply scaled jerk displacements to servo positions */
            *pan_pulse += jerkPanAmount * jerk_factor;   // Horizontal jerk
            *tilt_pulse += jerkTiltAmount * jerk_factor; // Vertical jerk
        }
    } else if (currentTime % jerk_chance == 0) {
        /* Time to potentially start a new jerk - uses modulo for pseudo-random timing */
        jerkActive = 1;                    // Activate jerk effect
        lastJerkTime = currentTime;        // Record start time
        jerkDuration = this_jerk_duration; // Set effect duration

        /* Generate random jerk direction and magnitude */
        uint8_t jerk_direction = currentTime % 6; // 6 possible jerk directions
        switch (jerk_direction) {
            case 0: // Pure pan left
                jerkPanAmount = -jerk_strength;
                jerkTiltAmount = 0;
                break;
            case 1: // Pure pan right
                jerkPanAmount = jerk_strength;
                jerkTiltAmount = 0;
                break;
            case 2: // Pure tilt up
                jerkPanAmount = 0;
                jerkTiltAmount = -jerk_strength;
                break;
            case 3: // Pure tilt down
                jerkPanAmount = 0;
                jerkTiltAmount = jerk_strength;
                break;
            case 4: // Diagonal up-right (70% strength each axis)
                jerkPanAmount = jerk_strength * 0.7f;
                jerkTiltAmount = -jerk_strength * 0.7f;
                break;
            case 5: // Diagonal down-left (70% strength each axis)
                jerkPanAmount = -jerk_strength * 0.7f;
                jerkTiltAmount = jerk_strength * 0.7f;
                break;
        }

        /* Higher difficulty levels occasionally have extra strong jerks */
        if (current_cycle >= 1 && (currentTime % 100 < 20)) {
            /* 20% chance on medium/hard levels: boost jerk by 50% */
            jerkPanAmount *= 1.5f;
            jerkTiltAmount *= 1.5f;
        }
    }

    /* === FINAL EFFECT COMBINATION === */
    /* Add shake effects on top of gyro-controlled movement */
    *pan_pulse += shake_pan;   // Continuous shake on pan axis
    *tilt_pulse += shake_tilt; // Continuous shake on tilt axis

    /* === SAFETY CLAMPING === */
    /* Ensure servo pulse widths stay within safe operating range */
    /* Standard servo range: 1000μs (full left/down) to 2000μs (full right/up) */
    *pan_pulse = (*pan_pulse < 1000) ? 1000 : ((*pan_pulse > 2000) ? 2000 : *pan_pulse);
    *tilt_pulse = (*tilt_pulse < 1000) ? 1000 : ((*tilt_pulse > 2000) ? 2000 : *tilt_pulse);
}

/**
  * @brief  Simple movement processing with only gyroscope integration (no effects)
  * @details Basic movement processing for testing or simpler applications:
  *          1. Read gyroscope angular rates
  *          2. Integrate to get orientation angles
  *          3. Apply deadzones to prevent drift
  *          4. Convert to servo pulse widths with gain scaling
  *
  *          This function excludes shake and jerk effects for clean gyro control.
  *
  * @param  deltaTime: Frame time in seconds (typically 0.02s for 50Hz)
  * @param  gain_multiplier: Sensitivity multiplier (1.0-1.6 typical range)
  * @param  pan_pulse: Output pointer for horizontal servo pulse width (μs)
  * @param  tilt_pulse: Output pointer for vertical servo pulse width (μs)
  * @retval None (results returned via pan_pulse and tilt_pulse pointers)
  * @note   Use this for testing gyro functionality without game effects
  * @note   No safety clamping applied - ensure gain_multiplier is reasonable
  */
void Gyro_ProcessMovement(float deltaTime, float gain_multiplier, uint32_t* pan_pulse, uint32_t* tilt_pulse)
{
    /* === GYROSCOPE DATA ACQUISITION === */
    /* Read current angular rates from all three axes */
    Gyro_ReadXYZ(gyro_data);

    /* === NUMERICAL INTEGRATION === */
    /* Integrate angular rates to track absolute orientation */
    accumulated_angle[0] += gyro_data[0] * deltaTime; // Roll integration
    accumulated_angle[1] += gyro_data[1] * deltaTime; // Pitch integration
    accumulated_angle[2] += gyro_data[2] * deltaTime; // Yaw integration

    /* === DEADZONE APPLICATION === */
    /* Zero out small angles to prevent gyro drift accumulation */
    if (fabsf(accumulated_angle[1]) < 0.5f) accumulated_angle[1] = 0.0f; // Pitch deadzone
    if (fabsf(accumulated_angle[2]) < 0.5f) accumulated_angle[2] = 0.0f; // Yaw deadzone

    /* === SERVO CONVERSION === */
    /* Convert orientation angles to servo pulse widths */
    /* 1500μs center + angle * 10 * sensitivity */
    *pan_pulse = 1500 + (int)(accumulated_angle[2] * 10.0f * gain_multiplier);  // Yaw → Pan
    *tilt_pulse = 1500 - (int)(accumulated_angle[1] * 10.0f * gain_multiplier); // Pitch → Tilt (inverted)
}

/**
  * @brief  Reset all movement tracking variables to initial state
  * @details Clears accumulated angles and all game effect states:
  *          - Sets all accumulated angles to 0 degrees
  *          - Deactivates any active jerk effects
  *          - Resets shake phase counter
  *          - Clears jerk displacement values
  *
  *          Call this when movement stops or when restarting a level.
  *
  * @param  None
  * @retval None
  * @note   Does not affect gyroscope calibration or filter state
  * @note   Should be called when PTU movement becomes inactive
  */
void Gyro_ResetAngles(void)
{
    /* === RESET ORIENTATION TRACKING === */
    accumulated_angle[0] = 0.0f; // Reset roll angle to 0°
    accumulated_angle[1] = 0.0f; // Reset pitch angle to 0°
    accumulated_angle[2] = 0.0f; // Reset yaw angle to 0°

    /* === RESET GAME EFFECTS === */
    jerkActive = 0;       // Deactivate any current jerk effect
    shakePhase = 0;       // Reset continuous shake to phase 0
    jerkPanAmount = 0;    // Clear horizontal jerk displacement
    jerkTiltAmount = 0;   // Clear vertical jerk displacement
}

/**
  * @brief  Get current jerk effect status for debugging and monitoring
  * @details Simple getter function to check if jerk disturbance is currently
  *          affecting servo movement. Useful for debugging game difficulty
  *          and displaying status information.
  *
  * @param  None
  * @retval 1 if jerk effect is currently active, 0 if inactive
  * @note   Used by main loop for status display (shows 'J' when active)
  */
uint8_t Gyro_IsJerkActive(void)
{
    return jerkActive;
}

/**
  * @brief  Get current accumulated orientation angles for monitoring
  * @details Copies current integrated angles to output array for debugging,
  *          monitoring, or external processing. Angles represent total
  *          rotation from the initial position when tracking started.
  *
  * @param  angles: Pointer to 3-element float array for output [Roll, Pitch, Yaw] in degrees
  * @retval None (results returned via angles array)
  * @note   Angles are in degrees, not radians
  * @note   Roll (X) is typically unused in 2-axis servo system
  */
void Gyro_GetAngles(float* angles)
{
    angles[0] = accumulated_angle[0]; // Roll angle (X-axis) in degrees
    angles[1] = accumulated_angle[1]; // Pitch angle (Y-axis) in degrees
    angles[2] = accumulated_angle[2]; // Yaw angle (Z-axis) in degrees
}

/**
  * @brief  Get current angular rates for monitoring and debugging
  * @details Copies the most recent filtered gyroscope readings to output array.
  *          These are the instantaneous angular velocities, not integrated angles.
  *          Values are post-calibration and post-filtering.
  *
  * @param  rates: Pointer to 3-element float array for output [X, Y, Z] in deg/s
  * @retval None (results returned via rates array)
  * @note   Values are filtered and calibrated angular rates in degrees/second
  * @note   Z-axis may be negated compared to raw sensor data
  */
void Gyro_GetRates(float* rates)
{
    rates[0] = gyro_data[0]; // X-axis angular rate (roll) in deg/s
    rates[1] = gyro_data[1]; // Y-axis angular rate (pitch) in deg/s
    rates[2] = gyro_data[2]; // Z-axis angular rate (yaw) in deg/s
}

/**
  * @brief  Calibrate gyroscope by measuring and compensating for bias offsets
  * @details Performs automatic gyroscope calibration by:
  *          1. Resetting all calibration offsets to zero
  *          2. Resetting filter state for clean measurements
  *          3. Waiting for sensor stabilization (100ms delay)
  *          4. Taking multiple samples while device is stationary
  *          5. Calculating average bias for each axis
  *          6. Storing bias values for automatic compensation
  *
  *          CRITICAL: Device must remain completely stationary during calibration!
  *
  * @param  num_samples: Number of samples to average (recommended: 100-500)
  *                     More samples = better accuracy but longer calibration time
  * @retval None
  * @warning Device MUST be completely stationary during entire calibration process
  * @note   Calibration typically takes 0.5-2.5 seconds depending on sample count
  * @note   Should be performed after power-on and whenever significant bias is detected
  */
void Gyro_Calibrate(uint16_t num_samples)
{
    float sum_x = 0.0f, sum_y = 0.0f, sum_z = 0.0f; // Bias accumulation variables
    float temp_readings[3];                          // Temporary reading buffer
    uint16_t i;                                      // Loop counter

    /* === RESET CALIBRATION STATE === */
    /* Clear any previous calibration offsets */
    gyro_offset_x = 0.0f; // Zero X-axis bias
    gyro_offset_y = 0.0f; // Zero Y-axis bias
    gyro_offset_z = 0.0f; // Zero Z-axis bias

    /* Reset filter for clean calibration readings */
    filter_initialized = 0; // Force filter re-initialization

    /* Reset movement tracking to clean state */
    Gyro_ResetAngles();

    /* === SENSOR STABILIZATION === */
    /* Wait for gyroscope to settle after configuration changes */
    Custom_Delay(100); // 100ms stabilization delay

    /* === BIAS MEASUREMENT === */
    /* Collect multiple samples to average out noise */
    for (i = 0; i < num_samples; i++) {
        Gyro_ReadXYZ(temp_readings);  // Read current gyro values
        sum_x += temp_readings[0];    // Accumulate X-axis readings
        sum_y += temp_readings[1];    // Accumulate Y-axis readings
        sum_z += temp_readings[2];    // Accumulate Z-axis readings
        Custom_Delay(5);              // 5ms delay between samples (200Hz sampling)
    }

    /* === BIAS CALCULATION === */
    /* Calculate average bias for each axis */
    gyro_offset_x = sum_x / num_samples; // Average X-axis bias
    gyro_offset_y = sum_y / num_samples; // Average Y-axis bias
    gyro_offset_z = sum_z / num_samples; // Average Z-axis bias

    /* === POST-CALIBRATION CLEANUP === */
    /* Reset filter state after calibration */
    filter_initialized = 0; // Filter will be re-seeded with first post-calibration reading
}

/**
  * @brief  Configure low-pass filter strength for noise reduction
  * @details Sets the exponential moving average filter coefficient used to smooth
  *          noisy gyroscope readings. The filter equation is:
  *          filtered_new = α * filtered_old + (1-α) * raw_new
  *
  *          Filter characteristics:
  *          - 0.0 = No filtering (use raw values) - maximum responsiveness, maximum noise
  *          - 0.5 = Light filtering - good balance of responsiveness and smoothing
  *          - 0.8 = Medium filtering - recommended for most applications
  *          - 0.95 = Heavy filtering - very smooth but slow response
  *          - 0.99 = Maximum filtering - extremely smooth but very sluggish
  *
  * @param  strength: Filter coefficient (0.0 to 0.99)
  *                  Higher values = more filtering = smoother but slower response
  * @retval None
  * @note   Filter is automatically reset when strength changes
  * @note   Value is clamped to 0.0-0.99 range for stability
  * @note   Changes take effect on next Gyro_ReadXYZ() call
  */
void Gyro_SetFilterStrength(float strength)
{
    /* === INPUT VALIDATION AND CLAMPING === */
    /* Ensure filter strength is within valid range */
    if (strength < 0.0f) strength = 0.0f;   // Minimum: no filtering
    if (strength > 0.99f) strength = 0.99f; // Maximum: avoid filter freeze at 1.0

    /* === UPDATE FILTER CONFIGURATION === */
    filter_strength = strength; // Store new filter coefficient

    /* === RESET FILTER STATE === */
    /* Force filter re-initialization with new coefficient */
    filter_initialized = 0; // Next reading will seed filter with fresh value
}
