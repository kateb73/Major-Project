# Night out at The Rose...

Guten Morgen kind tron markers. We know this semester has been hard on you, so what other way that to relax is by spending a night at The Rose on Thursday night. To prepare you, we have given you a few games so you can practice, with the potential reward of winning a big prize.


## Project Overview.
This is an interactive mechatronic treasure hunt that simulates a night at a local pub through three game-like modules: ID Check, Drink Tray Balancing, and the Pokies. Each module features sensor-based inputs, real-time processing, and physical feedback via actuators and LEDs. Upon successfully completing all modules, the final prize drawer unlocks.

---

## System Architecture

### Module 1: ID Check

- **Purpose**: Simulates checking ID at the pub entrance.
- **Hardware**:
  - RFID or capacitive touch sensor
  - LED indicator or servo-controlled gate
- **Software**:
  - Validates presented ID/token
  - Rejects invalid entries with feedback
- **Outcome**: Grants access to Module 2 if valid.

- put in how to test, pseudocode, how it is integrated etc.

---

### Module 2: Drink Tray Balancing (Runs on Separate STM32)
This module uses the pan tilt unit and the inbuilt I3G4250D gyroscope in the STM32 board to simulate balancing a drink tray. The system challenges users to maintain balance through 3 progressive difficulty levels, each lasting 10 seconds. Players use gyroscopic feedback to control servo motors while avoiding sudden movements that could 'spill drinks'. Noise, jerk and shaking motions are introduced throughout each level to increase difficulty.

## Hardware Components

- **STM32F303VC** microcontroller
- **Gyroscope sensor** (I2C interface) for motion detection
- **2x Servo motors** (Pan & Tilt) controlled via PWM (TIM2)
- **PA0 Button** - Start new level/cycle
- **PA2 Button** - Fail condition button (interrupt-driven)
- **PC0 Pin** - Start signal from companion board
- **USART1** - Serial debugging output (115200 baud)
- **Board-to-board communication** for game coordination

### Hardware connections
- PA15 to PWM1
- PA1 to PWM2
- Failure button to PA2
- PTU grounds both connected to grounds on STM

The drinks board has been 3D printed, and the wiring has been soldered to the button

## Software Architecture

### Core Modules

| Module | Purpose | Key Features | Hardware Interface |
|--------|---------|--------------|-------------------|
| **gyro.c** | Motion sensing & servo control | Gyro reading, filtering, servo PWM output | I2C1, TIM2 CH1/CH2 |
| **timer.c** | Level timing & fail button | 10-second cycles, interrupt handling | PA2 (EXTI2_TSC), system tick |
| **ptu_control.c** | Movement enabling & button logic | Start button debouncing, movement states | PA0 (GPIO polling) |
| **for_drinks.c** | Board communication & GPIO | Inter-board messaging, pin configuration | PC0, SPI1 |
| **serial.c** | Debug output | Status messages and diagnostics | USART1 |

### System Integration Flow

```
Main Loop ──> Board Communication Check ──> Button Processing PA0
    ▲                                              │
    │                                              ▼
Level Timer <── Process Motion & Update Servos ◄── Gyro Data Reading
    │                     │                           │
    ▼                     ▼                           ▼
Center Servos         Movement Active?            Movement Active?
& Reset                   │                           │
    ▲                     ▼                           ▼
    └─────────────── [Yes] Process Motion      [No] Center & Reset

PA2 Interrupt ──> Fail Button Handler ──> Set Fail Flag ──> Main Loop Processes Flag ──> Level Restart
```

## Module Details

### Submodule 1: Gyroscope and Servo Control (gyro.c)

This module handles real-time motion sensing using the STM32F303's built-in I3G4250D gyroscope and translates gyroscopic data into servo commands for the pan-tilt unit via PWM. It implements filtering algorithms to reduce noise and provides shake/jerk detection for realistic game mechanics.

### How to Use this Module

To use the gyroscope and servo control module, initialize the I2C interface, calibrate the sensor, and configure servo PWM output:

```c
Gyro_Init()                        // Initialize I2C1 and gyroscope sensor
Gyro_SetFilterStrength(0.85f)      // Configure low-pass filter (0.0-1.0)
Gyro_Calibrate(200)                // Calibrate with 200 samples for offset correction
Gyro_InitShakeAndJerk()            // Initialize motion detection algorithms

// In main loop:
Gyro_ReadXYZ(gyroData)             // Read raw gyro data (degrees/second)
Gyro_ProcessMotionAndUpdateServos( // Process and apply to servos
    gyroData, angle, deltaTime, currentTime,
    &pan_pulse, &tilt_pulse, debug_string)
```

The module automatically converts angular velocities to servo positions using configurable gain factors and applies safety limits to prevent servo damage.

### How to Test

1. **Sensor Verification**: Flash the program and observe serial output at 115200 baud. You should see gyro readings updating at ~50Hz with values near zero when stationary.

2. **Calibration Test**: Place the board on a stable surface during initialization. The calibration routine will sample 200 readings and calculate offset values. Verify that post-calibration readings are close to zero.

3. **Servo Response**: Gently tilt the board in different directions and observe servo movement.

4. **Filter Testing**: Compare filtered vs. unfiltered data by adjusting `Gyro_SetFilterStrength()`. Higher values (0.9+) should produce smoother but more delayed responses.

5. **Shake Detection**: Rapidly shake the board and verify that shake/jerk events are detected and logged via serial output.

### Submodule 2: Timer and Interrupt Management (timer.c)

This module provides precise timing for the 10-second level cycles and handles the PA2 fail button interrupt. It ensures accurate level progression and prevents timing conflicts between different system events. It also has custom delay functions and includes the gain for each level.

#### How to Use this Module

Initialise the timer system and fail button interrupt handling:

```c
Timer_InitFailButtonInterrupt()    // Configure PA2 as EXTI2_TSC interrupt
Timer_StartMovementCycle()         // Begin a new 10-second level
Timer_UpdateMovementStatus()       // Check if current level is active (call in main loop)
Timer_CheckFailButtonInterrupt()  // Process fail button flag (call in main loop)

// Query functions:
Timer_GetCycleCount()              // Returns completed level count (0-3)
```

The module uses the STM32's system tick for timing and implements proper interrupt debouncing to prevent false triggers.

#### How to Test

1. **Level Timing**: Start a level and verify it automatically ends after exactly 10 seconds using serial timestamps.

2. **Fail Button**: Press PA2 during an active level. The level should immediately restart, and the cycle count should not increment.

3. **Button Debouncing**: Rapidly press PA2 multiple times. Only one fail event should register per press.

4. **Timing Conflicts**: Press PA2 immediately after a level completes. Verify the 500ms safety delay prevents interference.

5. **Cycle Progression**: Complete 3 full levels and verify the system sets the completion flag and sends the final message.

### Submodule 3: PTU Control and Button Management (ptu_control.c)

This module manages the overall PTU movement state and handles the PA0 start button with debouncing. It coordinates between the timer system and movement control to ensure proper game flow.

#### How to Use this Module

Initialize PTU control and manage movement states:

```c
PTU_Init()                         // Initialize GPIO and movement state
PTU_EnableMovement()               // Allow levels to start (called after PC0 signal)
PTU_CheckButton()                  // Poll PA0 button (call every 50ms in main loop)

// State query functions:
PTU_IsMovementEnabled()            // Check if system is ready for levels
PTU_IsMovementActive()             // Check if a level is currently running
```

The module implements software debouncing and prevents level starts at the wrong time (e.g., during active levels or after completion).

#### How to Test

1. **Button Debouncing**: Rapidly press PA0 and verify only one level starts per clean press.

2. **State Management**: Verify that PA0 only starts levels when movement is enabled and no level is active.

3. **Integration**: Confirm that PA0 starts levels, which then run for 10 seconds automatically.

4. **Completion Handling**: After 3 levels, verify PA0 no longer starts new levels.

### Submdule 4: Board Communication (for_drinks.c)

This module handles communication with companion boards and manages the PC0 start signal. It implements the protocol for coordinating game state across multiple modules in the complete system. This is what allows the module to be integrated 

#### How to Use this Module

Initialize board communication and monitor for start signals:

```c
BoardComm_Init()                   // Initialize SPI and GPIO for communication
BoardComm_CheckForStartSignal()   // Check PC0 state (returns 1 when ready)
BoardComm_SendCommand(cmd)         // Send completion messages (1=level done, 3=all done)
BoardComm_Update()                 // Process incoming commands (call in main loop)
```

The module supports both PC0 polling and automatic message sending for seamless integration.

#### How to Test

1. **PC0 Signal**: Manually drive PC0 high and verify the system enables movement.

2. **Message Sending**: Complete levels and verify commands 1 and 3 are sent at appropriate times.

3. **Override Mode**: Test with PC0 permanently high (override mode) for standalone operation.

### Integration Task

The final integration demonstrates modular embedded design by combining all four submodules into the drink tray game.

### Complete System Flow

```
MAIN_SYSTEM_OPERATION:
    INITIALIZATION:
        - Configure all GPIO pins (PA0, PA2, PC0)
        - Initialize I2C1 for gyroscope communication
        - Setup TIM2 PWM for servo control (CH1=Pan, CH2=Tilt)
        - Enable PA2 interrupt (EXTI2_TSC) for fail button
        - Calibrate gyroscope with 200 samples
        - Center servos to neutral position (1500μs pulse width)
        - Initialize board communication (SPI1)
    
    WHILE(forever):
        // Wait for system enable signal
        IF PC0_signal_received:
            PTU_EnableMovement()
            SerialOutputString("System enabled, press PA0 to start Level 1")
        
        // Process start button with debouncing
        IF PA0_pressed AND movement_enabled AND not_all_levels_complete:
            Timer_StartMovementCycle()  // Begin 10-second countdown
            Gyro_ResetAngles()          // Clear accumulated angles
            SerialOutputString("Level X started - 10 seconds")
        
        // Real-time motion processing during active levels
        IF Timer_UpdateMovementStatus() == ACTIVE:
            Gyro_ReadXYZ(gyroData)      // Sample at ~50Hz
            Gyro_ApplyFilter(gyroData)   // Low-pass filter for stability
            Gyro_ProcessMotionAndUpdateServos(
                gyroData, angle, deltaTime, currentTime,
                &pan_pulse, &tilt_pulse, debug_string)
            Gyro_CheckExcessiveMovement() // Detect shaking/jerking
        ELSE:
            Gyro_CenterServos()         // Return to neutral position
            Gyro_ResetShakeAndJerk()    // Clear motion detection state
        
        // Handle automatic level completion
        IF Timer_LevelComplete():
            Custom_Delay(500)           // Safety delay prevents button conflicts
            BoardComm_SendCommand(1)    // Signal level completion
            cycle_count++
            
            IF cycle_count >= 3:
                BoardComm_SendCommand(3) // Signal final completion
                drink_tray_complete = TRUE
                SerialOutputString("ALL LEVELS COMPLETE!")
            ELSE:
                SerialOutputString("Level complete! Press PA0 for next level")
        
        // Process fail button interrupt flag
        IF Timer_CheckFailButtonInterrupt():
            SerialOutputString("LEVEL FAILED! Press PA0 to retry")
            Gyro_ResetAngles()          // Reset accumulated motion
            Gyro_CenterServos()         // Return to neutral
            // Cycle count unchanged - player retries same level
        
        BoardComm_Update()              // Process incoming messages
        Custom_Delay(20)                // 50Hz main loop timing
```

### How to Test the Complete System

1. **System Startup**: Power on the board and verify initialization messages via serial terminal.

2. **PC0 Enable**: Apply 3.3V to PC0 and confirm "System enabled" message appears.

3. **Level 1**: Press PA0 and verify:
   - Serial message "Level 1 started"
   - Gyro data streaming at ~50Hz
   - Servos responding to board tilt
   - Automatic completion after 10 seconds

4. **Fail Condition**: During an active level, press PA2 and verify:
   - Immediate level termination
   - "LEVEL FAILED" message
   - Servos return to center
   - Same level restarts when PA0 pressed again

5. **Level Progression**: Complete 3 levels successfully and verify:
   - Level counter increments (1→2→3)
   - Final "ALL LEVELS COMPLETE" message
   - PA0 no longer starts new levels
   - Completion command sent to companion board

6. **Real-time Performance**: Monitor serial output timing to verify 50Hz operation and 20ms main loop consistency.

## Technical Implementation Details

### Critical Timing Specifications

- **Main Loop Frequency**: 50Hz (20ms period) for responsive control
- **Gyro Sample Rate**: ~50Hz via I2C1 at 400kHz
- **Servo PWM**: 50Hz (20ms period) with 1000-2000μs pulse width range
- **Level Duration**: Exactly 10.000 seconds using system tick timing
- **Safety Delay**: 500ms post-level delay prevents button conflicts
- **Button Debouncing**: 50ms minimum interval for both PA0 and PA2

### Memory Management

- **Static Allocation**: All buffers use compile-time allocation for deterministic behavior
- **Interrupt Safety**: Volatile variables for data shared between ISR and main loop
- **Stack Usage**: Recursive function calls avoided for predictable stack usage
- **Gyro Data**: Circular buffers for filtering with configurable depth

### Communication Protocols

- **I2C1 (Gyroscope)**: 400kHz fast mode, 7-bit addressing, polling-based
- **SPI1 (Board Comm)**: Mode 0, 8-bit transfers, NSS software management
- **USART1 (Debug)**: 115200 baud, 8N1, interrupt-driven transmission
- **GPIO**: Direct register access for maximum speed on critical pins

## Configuration Options

### Gyroscope Settings
```c
#define GYRO_FILTER_STRENGTH    0.85f   // Low-pass filter coefficient (0.0-1.0)
#define GYRO_CALIBRATION_SAMPLES 200    // Offset calibration sample count
#define GYRO_DEADZONE_THRESHOLD  2.0f   // Ignore small movements (deg/s)
#define GYRO_MAX_RATE           500.0f   // Saturation limit (deg/s)
```

### Servo Control Parameters
```c
#define SERVO_CENTER_PULSE      1500    // Neutral position (μs)
#define SERVO_MIN_PULSE         1000    // Minimum pulse width (μs)
#define SERVO_MAX_PULSE         2000    // Maximum pulse width (μs)
#define SERVO_GAIN_PAN          2.5f    // Pan sensitivity multiplier
#define SERVO_GAIN_TILT         2.5f    // Tilt sensitivity multiplier
```

### Timing Configuration
```c
#define LEVEL_DURATION_MS       10000   // 10 seconds per level
#define SAFETY_DELAY_MS         500     // Post-level delay
#define BUTTON_DEBOUNCE_MS      50      // Button debouncing period
#define MAIN_LOOP_PERIOD_MS     20      // 50Hz main loop
```

### System Limits
```c
#define TOTAL_LEVELS            3       // Number of levels to complete
#define MAX_CYCLE_COUNT         3       // Same as TOTAL_LEVELS
#define FAIL_BUTTON_TIMEOUT_MS  100     // PA2 interrupt timeout
```

## Constraints and Limitations

### Hardware Constraints
- **Fixed servo range**: 1000-2000μs pulse width limits physical movement
- **I2C bus speed**: 400kHz maximum limits gyro sample rate to ~50Hz
- **Single interrupt priority**: PA2 interrupt may be delayed by other ISRs
- **GPIO voltage levels**: 3.3V logic only, no 5V tolerance on critical pins

### Software Limitations
- **Fixed buffer sizes**: Gyro filter depth and serial buffers are compile-time constants
- **Single gyroscope**: No sensor fusion or redundancy for critical applications
- **Blocking delays**: `Custom_Delay()` calls block all other processing
- **No error recovery**: Hardware failures (servo disconnect, gyro failure) not handled
- **Limited message queue**: Board communication limited to simple command/response

### Performance Constraints
- **Memory usage**: ~2KB RAM for buffers and state variables
- **CPU utilization**: ~60% at 50Hz with filtering and servo control
- **Interrupt latency**: PA2 response time depends on main loop timing
- **Servo resolution**: PWM timer resolution limits position accuracy to ~1μs

## Troubleshooting and Debug Features

### Common Issues and Solutions

1. **Gyro not responding**
   ```c
   // Check I2C communication in debug output
   if (Gyro_Init() != 0) {
       SerialOutputString("ERROR: Gyro initialization failed");
   }
   ```

2. **Servos not moving**
   ```c
   // Verify PWM signal generation
   HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);  // Pan
   HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);  // Tilt
   ```

3. **PA2 interrupt not working**
   ```c
   // Check interrupt configuration
   NVIC_EnableIRQ(EXTI2_TSC_IRQn);
   ```

### Debug Output Examples

```
Gyro initialized successfully
Calibration complete: X offset=-1.2, Y offset=0.8, Z offset=-0.3
System enabled, press PA0 to start Level 1
Level 1 started - 10 seconds
Cyc:1 G:85% S:1 P P:1650 T:1420
Level 1 complete! Press PA0 for Level 2
```

### Serial Monitoring

The system provides comprehensive debug output at 115200 baud:
- **Initialization status**: Module startup and calibration results
- **Real-time data**: Gyro readings, servo positions, and timing information
- **Event logging**: Button presses, level transitions, and error conditions
- **Performance metrics**: Loop timing and interrupt frequency

### Future Improvements

#### Advanced Features
- **Sensor fusion**: Combine gyroscope with accelerometer for improved accuracy
- **Remote monitoring**: Web interface for real-time system monitoring

This comprehensive drink tray stabilisation system demonstrates advanced embedded programming techniques while providing an engaging interactive experience that challenges users' balance and coordination skills.



### Module 3: The Pokies

- **Purpose**: Simulates a slot machine.
- **Hardware**:
  - 7-segment display
  - Button input (with debouncing)
  - LED jackpot indicator
- **Software**:
  - Symbol cycling logic
  - Cheat switch override for deterministic win
- **Outcome**: Stops on win symbol if button is pressed correctly (or if cheat switch is active).

---

## Task Delegation

| Name    |  Assigned Tasks                                  |
|---------|----------------|--------------------------------------------------|
| Charlie |  Softpot age detection, python GUI |
| Kate    |  Gyroscope noise and movement         |
| James   | Drink game design and hardware, ADC            |
| Connor  | Breakbeam, set design              |
| George  | Pokies and servo chest opening    |

---

## Testing Plan

### General Strategy

- Each module tested independently prior to integration.
- Simulated sensor inputs used for unit testing.
- Edge cases verified for state transitions and error handling.

### Test Cases

| Module       | Test Description                          | Expected Outcome                          |
|--------------|-------------------------------------------|-------------------------------------------|
| ID Check     | Invalid token                             | Access denied, buzzer or LED alert        |
| Tray Balance | Tilt > ±10°                               | Reset balance timer, flash red LEDs       |
| Pokies       | Button press + cheat switch enabled       | Always win                                |
| Integration  | Complete all modules                      | Prize drawer unlocks                      |

---

## Integration Strategy

### Hardware Integration

- All modules share a **common 5V rail**, except Drink Tray (separate STM).
- Drink Tray outputs results via **UART or GPIO flag** to master STM.
- Final state machine resides on main STM (ID + Pokies STM).

### Software Integration

- Central `game_state` variable tracks progression.
- Each module reports `PASS/FAIL` to main controller.
- UART used for inter-board communication (if required).
- Timeout mechanism resets system after inactivity.






