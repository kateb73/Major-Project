# Night out at The Tulip...

Guten Morgen kind tron markers. We know this semester has been hard on you, so what other way that to relax is by spending a night at The Rose on Thursday night. To prepare you, we have given you a few games so you can practice at 'The Tulip', with the potential reward of winning a big prize.


## Project Overview
This is an interactive mechatronic treasure hunt that simulates a night at a local pub through three game-like modules: ID Check, Drink Tray Balancing, and the Pokies. Each module features sensor-based inputs, real-time processing, and physical feedback via actuators and LEDs. Upon successfully completing all modules, the final prize drawer unlocks.

---

## System Architecture

# Module 1: ID Check

## Purpose
The ID Check module simulates the 'age verification' process at the entrance of a pub, ensuring only users meeting the age requirement (18 or older) can proceed to the next 'game' (pokies and drink carrying). It uses a breakbeam sensor to detect presence and sets off an 'alarm', if your ID is not checks, a softpot for age input for the ID check, and board-to-board communication to signal success or failure to the companion STM32 board (you may proceed). A red LED provides visual feedback for invalid entries, green LED for a valid entry, and a signal is sent to enable the next module upon successful validation.

## Hardware Components
- **STM32F3** microcontroller
- **Breakbeam sensor** connected to PA2 (input with pull-up) for detecting presence
- **Softpot sensor** connected to PA1 (ADC channel 2) for age input
- **Red LED** connected to PA3 (output) for visual feedback
- **Green LED** connected to PA4 (output) for visual feedback
- **PC0 pin** (output) for signaling success to the companion board
- **PC3 pin** (inputs with pull-down) interupt for using state signals
- **PC6, PC7 pins** (inputs with pull-down) for receiving game state signals
- **USART1** (serial interface, 115200 baud) for debugging output

### Hardware Connections
- **PA2**: Breakbeam sensor input (pull-up)
- **PA1**: Softpot sensor (ADC input)
- **PA3**: Red LED output (push-pull)
- **PA4**: Green LED output (push-pull)
- **PC0**: Output signal to companion board (push-pull)
- **PC2**: Voltage level from LDR
- **PC3**: Interrupt pin for communication with other boards
- **PA5**: Receives input signal from pokies module (pull down)
- **PC6, PC7**: Receives input from drink tray module (pull-down)
- **USART1 (PC4, PC5)**: Serial communication for debugging

The softpot and breakbeam sensors are connected to the STM32 board, with wiring soldered as needed for robust connections.

## Software Architecture

### Core Modules
| Module         | Purpose                              | Key Features                              | Hardware Interface         |
|----------------|--------------------------------------|-------------------------------------------|----------------------------|
| **breakbeam.c** | Detects presence via breakbeam       | Beam break detection, LED feedback        | PA2 (input), PA3, PA4 (outputs)  |
| **softpot.c**   | Reads and processes age input        | ADC reading, age mapping, serial output   | PA1 (ADC), USART1         |
| **serial.c**    | Serial communication for debugging   | Interrupt-driven TX/RX, buffer management | USART1 (PC4, PC5)         |
| **serialise.c** | Packs data for transmission          | Message formatting and sending     | USART1                    |
| **initialise.c**| Initializes peripherals and GPIO     | Clock, ADC, interrupt setup               | PA1, PA2, PA3, PC0, PC3   |
| **talktoboards.c** | Manages board-to-board communication | Signal sending/receiving, interrupt handling | PC0 (output), PC2 (interrupt), PA5 (input), PC3 (interrupt), PC6, PC7 (inputs) |
| **timer.c**     | Provides timing and delays           | Millisecond delays for LED blinking       | TIM2                      |

### System Integration Flow
```
Main Loop ──> Check Breakbeam (PA2) ──> Beam Broken?
    ▲                                   │
    │                                   ▼
    │                               [Yes] age_check = 0? ──> [No] Do Nothing
    │                                   │
    │                                   ▼
    │                               [Yes] Flash Red Light (PA3)
    │                                   (send message 1)
    │                                   │
    │                                   ▼
    │                               Process User Button Interrupt (PA0)
    │                                   │
    │                                   ▼
    │                               First Button Press?
    │                                   │
    │                                   ▼
    │                                [Yes] Read Softpot (PA1)
    │                                   (Map ADC to Age)
    │                                   │
    │                                   ▼
    └─────── [No] age_check = 0 <── Second button press.
              (send message 2)          Is age >= 18?
                                        │
                                        ▼
                                    [YES] Set age_check = 1
                                        (send message 3)
                                        │
                                        ▼
                                    [Yes] Set PC0 and PA4 to High
                                          Send Message (3)
                                        │
                                        ▼
                                    When PC2 interrupt 
                                    Read PA5
                                    Send messages (4-7)
                                        │
                                        ▼
                                    When PC3 interrupt 
                                    Read PC6, PC7
                                    Send Message (8-9)
```

## Module Details

### Submodule 1: Breakbeam Detection (breakbeam.c)
This submodule monitors the breakbeam sensor on PA2 to detect user presence. When the beam is broken, it triggers age checking via the softpot and provides visual feedback by blinking the red LED on PA3 if the age check fails.

#### How to Use this Module
Initialize GPIO for the breakbeam sensor and LED, then call the detection function in the main loop:
```c
void breakbeam_gpio_init(void);  // Configure PA2 (input), PA3 and PA4 (outputs)
void breakbeam_check(void);      // Check PA2 state and handle LED blinking 
```
The module sends a message (code 1) when the beam is broken and the age check is not yet complete, and blinks the LED for 20 cycles (100ms on, 100ms off) if the age check fails.

#### How to Test
1. **Breakbeam Detection**: Block the breakbeam sensor (PA2 should go low). Verify the serial output shows message code 1 being sent.
2. **LED Feedback**: If age check is not complete, verify the red LED (PA3) blinks 20 times (100ms on/off cycles). If age check is complete, verify green LED (PA4) remains on.
3. **No Break**: Ensure the LED remains off when the beam is not broken.
4. **Serial Output**: Monitor USART1 at 115200 baud to confirm message transmission.

### Submodule 2: Softpot Age Detection (softpot.c)
This submodule reads the softpot sensor via ADC on PA1, maps the 12-bit ADC value to an age (0-100), and transmits the data via USART1 for debugging or external processing (e.g., Python GUI).

#### How to Use this Module
Initialize the ADC and call the age-checking function:
```c
void ADC_enable(void);          // Configure ADC for PA1 (channel 2)
uint16_t ADC_read(void);        // Read 12-bit ADC value
void softpot_serial(uint16_t adc_val); // Pack and send ADC value
void check_age(void);           // Read ADC, map to age, send via serial
```
The age is calculated as `(ADC_value * 100) / 4095`, and a 250ms delay prevents excessive ADC reads.

#### How to Test
1. **ADC Reading**: Vary the softpot position and verify ADC values (0-4095) via serial output.
2. **Age Mapping**: Confirm the mapped age (0-100) corresponds to the ADC input (e.g., 2048 ≈ 50).
3. **Serial Transmission**: Check that packed data (with sentinels) is sent via USART1.
4. **Timing**: Ensure a 250ms delay between consecutive age checks.

### Submodule 3: Serial Communication (serial.c)
This submodule handles serial communication for debugging and data transmission, using interrupt-driven TX/RX with circular buffers. It supports sending age data and status messages to a Python GUI or terminal.

#### How to Use this Module
Initialize the serial port and send data:
```c
void SerialInitialise(uint32_t baudRate, SerialPort *serial_port, void (*completion_function)(uint32_t));
void SerialOutputBuffer(uint8_t *buffer, uint16_t buffer_length, SerialPort *serial_port);
```
The module uses a 115200 baud rate and a custom terminator (`#`) for message delimitation.

#### How to Test
1. **Initialization**: Verify USART1 initializes without errors (check RCC and GPIO settings).
2. **Data Transmission**: Send a test buffer and confirm it appears correctly on a serial terminal.
3. **Interrupt Handling**: Monitor `usart1_irq_count` to ensure interrupts are triggered for TX/RX.
4. **Terminator**: Confirm messages are terminated with `#` and correctly parsed by the receiver.

### Submodule 4: Board Communication (talktoboards.c)
This submodule manages communication with the companion STM32 board, using PC0 to signal successful age verification and PC3 (with PC6, PC7) and PC2 (with PA5) to receive game state signals. EXTI3 interrupt handles incoming PC6 and PC7 signals, and EXTI2 interrupt handles the PA5 signal. 

#### How to Use this Module
Initialize communication and manage signals:
```c
void age_check_comm_init(void); // Configure PC0 (output), PC3, PC6, PC7 (inputs)
void set_age_check_signal(uint8_t state); // Set PC0 high/low
void EXTI3_IRQHandler(void); // Handle PC3 interrupt and send messages (1-4)
```
Messages are sent based on the 2-bit combination of PC6 and PC7 states (00=1, 01=2, 10=3, 11=4).

#### How to Test
1. **PC0 Signal**: Set `age_check = 1` and verify PC0 goes high.
2. **PC3 Interrupt**: Apply a rising edge to PC3 and check that the correct message (4-7) is sent based on PC6/PC7 states.
3. **PC2 Interrupt**: Apply a rising edge to PC2 and check that the correct message (8-9) is sent based on PA5 state.
4. **Message Sending**: Confirm messages are transmitted via `send_message()` and appear on the serial terminal.
5. **Override Mode**: Set PC0 high manually to test standalone operation.

## Integration Task
The ID Check module integrates with the overall system by detecting user presence, validating age, and signaling the companion board to enable the Drink Tray Balancing module. It uses interrupt-driven communication and ADC for real-time processing.

## Complete System Flow
```
MAIN_SYSTEM_OPERATION:
    INITIALIZATION:
        - Enable clocks (GPIOA, GPIOC, GPIOE, ADC, USART1, SPI1)
        - Configure PA2 (breakbeam input), PA3 (LED output), PA1 (ADC)
        - Configure PC0 (output), PC3, PC6, PC7 (inputs)
        - Initialize ADC for softpot (channel 2)
        - Setup EXTI0 (PA0) and EXTI3 (PC3) interrupts
        - Initialize USART1 (115200 baud) and SPI1
        - Set initial state: age_check = 0, transmitting = 0
    
    WHILE(forever):
        // Check breakbeam sensor
        IF PA2_low AND age_check == 0:
            Send message (1) via serial
            Blink PA3 LED (20 cycles, 100ms on/off)
        
        // Process age check when transmitting
        IF transmitting:
            Read ADC (PA1)
            Map ADC to age (last_age = (ADC_value * 100) / 4095)
            Send ADC value via serial
            Delay 250ms
        
        // Handle EXTI0 interrupt (PA0 press)
        IF PA0_pressed AND transmitting == 0 AND age_check == 0:
            Set transmitting = 1
        ELSE IF PA0_pressed:
            Set transmitting = 0
            IF last_age >= 18:
                Set age_check = 1
                Set PC0 high
                Send message (3)
            ELSE:
                Send message (2)
                Blink PA3 LED
        
        // Handle EXTI3 interrupt (PC3 rising edge)
        IF PC3_triggered:
            Read PC6, PC7 states
            Send message (1-4) based on PC6/PC7 combination
```

## How to Test the Complete System
1. **System Startup**: Power on and verify initialization messages via serial terminal (115200 baud).
2. **Breakbeam Trigger**: Block the breakbeam (PA2) and confirm message code 1 is sent and LED blinks.
3. **Age Check**:
   - Vary the softpot (PA1) and verify age values (0-100) are sent via serial.
   - Set softpot to simulate age >= 18, press PA0, and confirm PC0 goes high and message 3 is sent.
   - Set softpot to age < 18, press PA0, and confirm message 2 is sent with LED blinking.
4. **Board Communication**: Apply a rising edge to PC3 with different PC6/PC7 combinations and verify messages 1-4 are sent.
5. **Real-time Performance**: Confirm ADC reads occur every 250ms and serial output is consistent.
6. **Integration**: Ensure setting `age_check = 1` enables the next module (check PC0 signal).

## Technical Implementation Details

### Critical Timing Specifications
- **Main Loop**: Polling-based, no fixed frequency, but ADC reads every 250ms
- **ADC Sampling**: Continuous mode, triggered by `ADC_CR_ADSTART`
- **LED Blinking**: 20 cycles of 100ms on/off (2 seconds total)
- **Serial Baud Rate**: 115200 baud, interrupt-driven
- **Interrupt Latency**: EXTI0 and EXTI3 prioritized (NVIC priorities 1 and 2)
- **Delay**: 250ms between ADC reads, 10us delay in EXTI3 handler

### Communication Protocols
- **USART1 (Debug)**: 115200 baud, 8N1, interrupt-driven
- **SPI1 (Board Comm)**: Mode 0, 4-bit data, software NSS
- **GPIO**: Direct register access for PA2, PA3, PC0, PC3, PC6, PC7
- **ADC**: 12-bit resolution, continuous mode, channel 2 (PA1)

### Configuration Options
#### ADC Settings
```c
#define ADC_CHANNEL             2       // PA1 for softpot
#define ADC_MAX_VALUE          4095    // 12-bit resolution
#define AGE_MAX                100     // Maximum mapped age
```

#### Serial Settings
```c
#define BAUD_RATE              115200  // USART1 baud rate
#define RX_TERMINATOR          '#'     // Message terminator
#define RX_BUFFER_SIZE         64      // RX buffer size
#define TX_BUFFER_SIZE         128     // TX buffer size
```

#### GPIO Settings
```c
#define BREAKBEAM_PIN          GPIO_PIN_2  // PA2
#define LED_PIN                GPIO_PIN_3  // PA3
#define SIGNAL_PIN             GPIO_PIN_0  // PC0
#define COMM_INPUT_PINS        (GPIO_PIN_3 | GPIO_PIN_6 | GPIO_PIN_7) // PC3, PC6, PC7
#define LED_BLINK_CYCLES       20      // Number of blink cycles
#define LED_BLINK_DURATION_MS  100     // On/off duration
```

#### System Limits
```c
#define AGE_THRESHOLD          18      // Minimum age for pass
#define MESSAGE_CODES          4       // Valid message codes (1-4)
#define ADC_READ_INTERVAL_MS   250     // ADC sampling interval
```

## Constraints and Limitations

### Hardware Constraints
- **ADC Resolution**: 12-bit limits age mapping precision
- **GPIO Voltage**: 3.3V logic only, no 5V tolerance
- **Breakbeam Sensitivity**: Assumes low signal when broken, requires pull-up
- **Single Interrupt Priority**: EXTI0 and EXTI3 may compete, with EXTI0 prioritized

### Software Limitations
- **Blocking Delays**: `delay_ms(100)` in `breakbeam_check` blocks the main loop
- **Fixed Message Codes**: Limited to codes 1-4 for board communication
- **No Error Recovery**: ADC or communication failures not handled
- **Single ADC Channel**: Only one softpot supported

## Troubleshooting and Debug Features

### Common Issues and Solutions
1. **Breakbeam Not Detecting**:
   ```c
   // Verify PA2 configuration
   if (!(GPIOA->IDR & GPIO_PIN_2)) {
       SerialOutputString("Breakbeam triggered", &USART1_PORT);
   }
   ```
2. **ADC Not Reading**:
   ```c
   // Check ADC initialization
   if (!(ADC1->ISR & ADC_ISR_ADRDY)) {
       SerialOutputString("ADC not ready", &USART1_PORT);
   }
   ```
3. **Serial Output Missing**:
   ```c
   // Verify USART1 configuration
   if (!(USART1->CR1 & USART_CR1_UE)) {
       SerialInitialise(BAUD_115200, &USART1_PORT, NULL);
   }
   ```

### Debug Output Examples
```
System initialized
Breakbeam triggered, sending message 1
Softpot value: 2048, Age: 50
Age check failed, message 2 sent
Age check passed, PC0 high, message 3 sent
PC3 interrupt: PC6=1, PC7=0, message 2 sent
```

### Serial Monitoring
- **Initialization**: Confirms clocks, GPIO, ADC, and USART setup
- **Real-time Data**: ADC values, mapped ages, and message codes
- **Event Logging**: Breakbeam triggers, interrupt events, and communication status
- **Error Reporting**: ADC failures, interrupt issues, or buffer overflows

## Future Improvements
- **Error Handling**: Add recovery for ADC or communication failures
- **Enhanced Feedback**: Use additional LEDs or a display for user feedback
- **Non-blocking Delays**: Replace `delay_ms` with timer-based non-blocking delays
- **Multiple Sensors**: Support additional inputs (e.g., RFID) for ID verification


### Module 2: The Pokies (Run on separate STM)

- **Purpose**: Simulates a slot machine.
- **Hardware**:
  - 18 LEDs (3 rows of 6 colours)
  - 3 595 Shift Registers to drive all LEDs
  - Button input (with debouncing)
  - Micro servo to open jackpot chest
- **Hardware Connections**
  - **PC1, PC2, PC3**: Used to drive LEDs through shift registers. Respectively serial, clock, and latch
  - **PC4**: Button input (interrupt based)
  - **PC5, PC6**: Win or fail signal, sent to GUI STM. Respectively signal value and interrupt trigger
  - **PC7, PC8**: Input from other modules to determine status of pokies. Respectively age_check and drinks_check
  - **PD3**: Servo motor. This must be configured in HAL, where TIM2_CH1 is configured as PWM output with prescaler 479 and ARR 1999
  - **GND**: Common with both other STMs

## Software Architecture

### Core Modules
| Module         | Purpose                              | Key Features                                              | Hardware Interface                   |
|----------------|--------------------------------------|-----------------------------------------------------------|--------------------------------------|
| **pokies.c**   | Core functions for running pokies    | Running the pokies, initialising                          | PC1, 2, 3, PD3 (output), PC4 (input) |
| **gpio.c**     | Functions for interfacing with GPIO  | Allow input and output from GPIO, and to other STMs       | PC5, 6 (output), PC7, 8 (input)      |
| **timer.c**    | Timer functions                      | Timer functions to allow for functioning of other modules | None                                 |

### System Integration Flow
```
Initialise ──> Interrupt flag set?
                |       |        ▲                
                |       |        |                 
               Yes      No       Reset Interrupt Flag
                |       |        |
                |       |------->|←------------| 
                ▼                              |
  ID Checked or not already running? -----No-->|
                |                              |
               Yes                             |
                |                        Send Fail Signal
                |                              ▲
                ▼                              |
            Run pokies                       Loss
                |                              |
                |                              |
                ▼                              |
          Drinks Completed?---------------No-->|
                |                              |
                ▼                              |
               Yes                             |
                |                              |
        1/3 Chance to Win                      |
                |                              |
                |                              |
               Win?-----------------------No-->|
                |
                |
               Yes
                |
                ▼
          Output winner
```
### Hardware Set Up
Uses 3 cascading 595 shift registers to run 18 LEDs in 3 lines of 6. Colours are red, yellow, white, green, blue, purple. Also has position servo motor linked to PWM.

For motor, ground is brown, 5V is red, PWM Pin (PD3) is yellow. Connect and it will work.

For Shift Registers. Refer to datasheet for pinout
* VCC is 5V, GND is ground. Qa is not connected.
* For the first register, SER is connected to PC1, for the next two, SER is connected to the QH' of the previous register.
* OE is connected to ground.
* RCLK is connected to PC3, all 3 connected.
* SRCLK is connected to PC2, all 3 connected.
* SRCLR is connected to VCC.
* For the first 2 registers, QH' is connected to the SER of the register after it, the third is not connected.
* QB-QG is connected to the LEDs, in the order mentioned above.
* QH is not connected.
  
<img width="165" alt="Screenshot 2025-05-26 at 7 02 31 pm" src="https://github.com/user-attachments/assets/09ffd077-863b-4baa-bbf9-2114c39d4a87" />

* The LED red wire is connected to the Q output of the shift registers
* The LED black wire is connected to ground via a resistor.
* For red, white, green, blue, I use a 900-1000ohm resistor. For purple, I use a 90ohm resistor. For yellow, I use a 330ohm reistor.

For the button interrupt, 5V is connected to one rail. The other rail is connected to ground through a resistor. PC0 is placed before the resistor, such that it is ground until the button is pressed and then it goes to 5V, interrupting on the rising edge.
### Module Details
#### Pokies.c
This module is focused on the core functions for running the pokies.

* runPokies - this is the function that actually runs the pokies. It takes the argument of drinks_check, to determine whether it can win or must lose. It outputs a lot to the three shift register pins, PC1, 2, 3, in order to drive the shift registers which drive the LEDs. It uses calculated delay times to simulate a 'slowing down'. If the argument is 0 it will always fail, if it is 1 then there is a 1/3 chance of winning.
* runWinner - this runs once you have won. It opens the chest, outputs winner to the GUI STM, and then flashes the LEDs.
* initialiseChestandLEDs - this initialises the chest to closed, and the LEDs to be all off
* initialiseGPIO - this initialises all GPIOs to their values, as well as the EXTI4 interrupt on PC4. This was put in pokies.c instead of gpio.c because it handles the interrupt, and all the other interrupt stuff fits in pokies.c better than gpio.c
* This module also contains helper functions for runPokies, and the interrupt handling for EXTI4 interrupt.

**Testing and Debugging**
To test these functions, a multimeter can be used to confirm pin settings. However, as many of these have rapidly changing pin values, it is recommended to test with the hardware already installed. Wiring issues are common with the LEDs, and also the shift registers, these should be your first port of call. To test the interrupt, set it to perform some visual cue whenever the interrupt flag is triggered, so you can see and confirm.

#### Gpio.c
This module includes GPIO functions for reading and writing pins, as well as sending and receiving data with other STMs

* GPIOC_WritePin - this functions writes a value HIGH or LOW to any pin 1-15 on GPIOC. It is not generalisable to other GPIOs, as only GPIOC is manually cofnigured (GPIOD is configured and used by HAL)
* GPIOC_ReadPin - this function returns the value 0 or 1 from any GPIOC pin 1-15. It only works for GPIOC for the same reason.
* age_check - this returns the age_check variable sent from the ID module. It encapsulates the complexity
* drinks_check - this returns the drinks_checlk variable sent from the Drinks Tray module. It encapsulates complexity
* send_win_or_fail - this sends an interrupt-based win or fail signal to the GUI STM

**Testing and Debugging**
This module is a lot easier to debug. Test read and write functionality by powering an LED or reading from VCC/GND. age_check and drinks_check just encapsulate complexity, and can be done in the same method. send_win_or_fail uses an interrupt, and so a rapidly changing pulse, thus to test it use the precofnigured interrupt on PC4 and test if that recieves, then see if the data is done right

#### Timer.c

* Custom_Delay - this function inputs a delay in ms, before continueing
* Custom_GetTick - this function gets the ticks in ms since the start of the program

**Testing and Debugging**
To test the delay function, turn an LED on or off for a given amount of time, and see if it works. To test the get tick function, compare it's value to HAL_GetTick and see if they are the same.


## Module 3: Drink Tray Balancing (Runs on Separate STM32)
This module uses the pan tilt unit and the inbuilt I3G4250D gyroscope in the STM32 board to simulate balancing a drink tray. The system challenges users to maintain balance through 3 progressive difficulty levels, each lasting 10 seconds. Players use gyroscopic feedback to control servo motors while avoiding sudden movements that could 'spill drinks'. Noise, jerk and shaking motions are introduced throughout each level to increase difficulty. A level is failed if the 'drink' (a ball) rolls off the board into the hopper, where it will cover an LDR which sets the end level condition.

### Hardware Components

- **STM32F303VC** microcontroller
- **Gyroscope sensor** (I2C interface) for motion detection
- **2x Servo motors** (Pan & Tilt) controlled via PWM (TIM2)
- **PA0 Button** - Start new level/cycle
- **PC2 LDR** - Fail condition LDR (interrupt-driven)
- **PC0 Pin** - Start signal from companion board
- **USART1** - Serial debugging output (115200 baud)
- **Board-to-board communication** for game coordination

#### Hardware connections
- PA15 to PWM1
- PA1 to PWM2
- Failure LDR to PC2
- PTU grounds both connected to grounds on STM

The drinks board has been 3D printed, and the wiring has been soldered to the LDR

### Software Architecture

#### Core Modules

| Module | Purpose | Key Features | Hardware Interface |
|--------|---------|--------------|-------------------|
| **gyro.c** | Motion sensing & servo control | Gyro reading, filtering, servo PWM output | I2C1, TIM2 CH1/CH2 |
| **timer.c** | Level timing | 10-second cycles, interrupt handling | system tick |
| **ptu_control.c** | Movement enabling & button logic | Start button debouncing, movement states | PA0 (GPIO polling) |
| **for_drinks.c** | Board communication & GPIO | Inter-board messaging, pin configuration | PC0, SPI1 |
| **serial.c** | Debug output | Status messages and diagnostics | USART1 |
| **ADC.c** | Analouge to digital conversion | Timer overflow interrupt driven ADC | PC2 |

#### System Integration Flow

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

LDR ADC Signal ──> Fail Condition Handler ──> Set Fail Flag ──> Main Loop Processes Flag ──> Level Restart
```

### Module Details

#### Submodule 1: Gyroscope and Servo Control (gyro.c)

This module handles real-time motion sensing using the STM32F303's built-in I3G4250D gyroscope and translates gyroscopic data into servo commands for the pan-tilt unit via PWM. It implements filtering algorithms to reduce noise and provides shake/jerk detection for realistic game mechanics.

#### How to Use this Module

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

#### How to Test

1. **Sensor Verification**: Flash the program and observe serial output at 115200 baud. You should see gyro readings updating at ~50Hz with values near zero when stationary.

2. **Calibration Test**: Place the board on a stable surface during initialization. The calibration routine will sample 200 readings and calculate offset values. Verify that post-calibration readings are close to zero.

3. **Servo Response**: Gently tilt the board in different directions and observe servo movement.

4. **Filter Testing**: Compare filtered vs. unfiltered data by adjusting `Gyro_SetFilterStrength()`. Higher values (0.9+) should produce smoother but more delayed responses.

5. **Shake Detection**: Rapidly shake the board and verify that shake/jerk events are detected and logged via serial output.

### Submodule 2: Timer and Interrupt Management (timer.c)

This module provides precise timing for the 10-second level cycles. It ensures accurate level progression and prevents timing conflicts between different system events. It also has custom delay functions and includes the gain for each level.

#### How to Use this Module

Initialise the timer system and fail button interrupt handling:

```c
Timer_StartMovementCycle()         // Begin a new 10-second level
Timer_UpdateMovementStatus()       // Check if current level is active (call in main loop)

// Query functions:
Timer_GetCycleCount()              // Returns completed level count (0-3)
```

The module uses the STM32's system tick for timing and implements proper interrupt debouncing to prevent false triggers.

#### How to Test

1. **Level Timing**: Start a level and verify it automatically ends after exactly 10 seconds using serial timestamps.

2. **Cycle Progression**: Complete 3 full levels and verify the system sets the completion flag and sends the final message.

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

### Submodule 4: Board Communication (for_drinks.c)

This module handles communication with the other STM32 boards and manages the PC0 start signal. It implements the protocol for coordinating game state across multiple modules in the complete system. This is what allows the module to be integrated. Depending on what level it is at, it outputs a debugging message through the other STM32. If the level fails, it outputs a different message. It does this via setting different GPIO pins either high or low.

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

### Submodule 5: Analogue to Digital Conversion (ADC.c)

This module configures ADC1 on the STM32F303 to perform single‐conversion captures on channel 3 (PC2) at a 1 kHz rate, using Timer 4 update events to trigger each conversion. End-of-sequence (EOS) interrupts hand off the 12-bit sample into a shared volatile variable for use elsewhere in your application

#### How to Use this Module

The LDR must be connected to power and ground through a resistor, with the PC2 pin connected to the circuit between the LDR and ground. 
```c
ADC_Enable_Single()                //Initialise the single-shot ADC conversion
TIM4_init()                        // Initialise Timer 4 at a 1 kHz rate, and auto-reload register set to 1
enableINterrupts()                 // Globally disable IRQs, enable TIM4 and ADC1_2 NVIC interrupts, re-enable IRQs

// In main loop: Process incomming values from ADC
while (1) {
    uint16_t sample = adc_value;    // Latest 12-bit ADC result ready from the ISR
    // e.g., send sample over serial:
    Serial;
    delay_ms(100);
}
```

#### How to Test

1. **Signal Source**: Apply a known analog voltage (e.g. from a potentiometer) to PC2 (ADC_IN3).
2. **Build & Flash**: Compile and flash your firmware to the STM32F3 Discovery (F303) board.
3. **Observe Conversion Triggers**: Verify that TIM4 update events occur at 1 kHz by toggling an LED or toggling a spare GPIO in TIM4_IRQHandler.
4. **Validate ADC Samples**: Use the debugger or serial printout (SerialOutputString) to confirm that adc_value reflects the applied voltage (0–4095).
5. **Interrupt Handling**: Confirm that the ADC EOS interrupt fires on each conversion and clears its flag properly (no missed samples).
6. **Stress Test**: Sweep the input voltage slowly and observe a smooth monotonic change in adc_value. Try abrupt voltage changes to ensure the system keeps up without overruns.


### Integration Task

The final integration demonstrates modular embedded design by combining all four submodules into the drink tray game.

### Complete System Flow

```
MAIN_SYSTEM_OPERATION:
    INITIALIZATION:
        - Configure all GPIO pins (PA0, PC2, PC0)
        - Initialize I2C1 for gyroscope communication
        - Setup TIM2 PWM for servo control (CH1=Pan, CH2=Tilt)
        - Enable TIM4 Interrupt (TIM4_IRQHandler)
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

        // Scale ADC value from original 12-bit output to 'high' or 'low'
        if (adc_value < 500) {
                  LDR_result = 1;
              } else {
                  LDR_result = 0;
              }

        // Convert ADC value to ASCII and send via serial
        int len = snprintf(buf, sizeof(buf), "%u\r\n", LDR_result);
        SerialOutputString((uint8_t*)buf, &USART1_PORT);

        // Reset level if ball falls off tray
        IF adc_value():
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

4. **Fail Condition**: During an active level, cover the LDR and verify:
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

### Technical Implementation Details

#### Critical Timing Specifications

- **Main Loop Frequency**: 50Hz (20ms period) for responsive control
- **Gyro Sample Rate**: ~50Hz via I2C1 at 400kHz
- **Servo PWM**: 50Hz (20ms period) with 1000-2000μs pulse width range
- **Level Duration**: Exactly 10.000 seconds using system tick timing
- **Safety Delay**: 500ms post-level delay prevents button conflicts
- **Button Debouncing**: 50ms minimum interval for PA0

### Communication Protocols

- **I2C1 (Gyroscope)**: 400kHz fast mode, 7-bit addressing, polling-based
- **SPI1 (Board Comm)**: Mode 0, 8-bit transfers, NSS software management
- **USART1 (Debug)**: 115200 baud, 8N1, interrupt-driven transmission
- **GPIO**: Direct register access

### Configuration Options

#### Gyroscope Settings
```c
#define GYRO_FILTER_STRENGTH    0.85f   // Low-pass filter coefficient (0.0-1.0)
#define GYRO_CALIBRATION_SAMPLES 200    // Offset calibration sample count
#define GYRO_DEADZONE_THRESHOLD  2.0f   // Ignore small movements (deg/s)
#define GYRO_MAX_RATE           500.0f   // Saturation limit (deg/s)
```

#### Servo Control Parameters
```c
#define SERVO_CENTER_PULSE      1500    // Neutral position (μs)
#define SERVO_MIN_PULSE         1000    // Minimum pulse width (μs)
#define SERVO_MAX_PULSE         2000    // Maximum pulse width (μs)
#define SERVO_GAIN_PAN          2.5f    // Pan sensitivity multiplier
#define SERVO_GAIN_TILT         2.5f    // Tilt sensitivity multiplier
```

#### Timing Configuration
```c
#define LEVEL_DURATION_MS       10000   // 10 seconds per level
#define SAFETY_DELAY_MS         500     // Post-level delay
#define BUTTON_DEBOUNCE_MS      50      // Button debouncing period
#define MAIN_LOOP_PERIOD_MS     20      // 50Hz main loop
```

#### System Limits
```c
#define TOTAL_LEVELS            3       // Number of levels to complete
#define MAX_CYCLE_COUNT         3       // Same as TOTAL_LEVELS
```

### Constraints and Limitations

### Hardware Constraints
- **Fixed servo range**: 1000-2000μs pulse width limits physical movement
- **I2C bus speed**: 400kHz maximum limits gyro sample rate to ~50Hz
- **Single interrupt priority**: TIM4 interrupt may be delayed by other ISRs
- **GPIO voltage levels**: 3.3V logic only, no 5V tolerance on critical pins
- **Fixed output messages**: Since transmitting to the other STM, there are only certain messages that can be outputted

### Software Limitations
- **Fixed buffer sizes**: Gyro filter depth and serial buffers are compile-time constants
- **Single gyroscope**: No sensor fusion or redundancy for critical applications
- **Blocking delays**: `Custom_Delay()` calls block all other processing
- **No error recovery**: Hardware failures (servo disconnect, gyro failure) not handled
- **Limited message queue**: Board communication limited to simple command/response

### Troubleshooting and Debug Features

#### Common Issues and Solutions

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

3. **LDR Output Signal Not Responding**
   ```c
   // Recalibrate the LDR_result threshold in main.c to current ambient lighting conditions
   if (adc_value < 500) {
       LDR_result = 1;
       } else {
         LDR_result = 0;
       }
   ```

#### Debug Output Examples

```
Gyro initialized successfully
Calibration complete: X offset=-1.2, Y offset=0.8, Z offset=-0.3
System enabled, press PA0 to start Level 1
Level 1 started - 10 seconds
Cyc:1 G:85% S:1 P P:1650 T:1420
Level 1 complete! Press PA0 for Level 2
```

#### Serial Monitoring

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




## Task Delegation

| Name    |  Assigned Tasks                                  |
|---------|------------------------------------------------------------------|
| Charlie |  Softpot age detection, python GUI |
| Kate    |  Gyroscope noise and movement         |
| James   | Drink game design and hardware, ADC            |
| Connor  | Breakbeam, arts and crafts manager              |
| George  | Pokies and servo chest opening    |

---

## Testing Plan






