# Pokies Setup, HAL and Hardware

## HAL

5 Pins Used:
PC0 - Used for push button interrupt
PC1 - Used for shift register SER (serial)
PC2 - Used for shift register SRCLK (serial clock)
PC3 - Used for shift register RCLK (latch)
PA15 - Used for motor enable PWM

How to configure pins:
PC0 - GPIO_EXTI0
PC1 - GPIO_Output
PC2 - GPIO_Output
PC3 - GPIO_Output
PA15 - TIM2_CH1

Other Configuration:

System Core:
In GPIO, ensure PC0,1,2,3 are there, unmodified
In NVIC, ensure EXTI line0 interrupt is enabled

Timers:
In TIM2, clock source = internal clock, channel 1 = PWM Generation CH1
Prescaler = 479, ARR = 1999


## Hardware
Uses 3 cascading 595 shift registers to run 18 LEDs in 3 lines of 6.
Colours are red, yellow, white, green, blue, purple.
Also has position servo motor linked to PWM.

For motor, ground is black, 5V is red, PWM Pin (PA15) is white. Connect and it will work.

* For Shift Registers. Refer to datasheet for pinout
* VCC is 5V, GND is ground. Qa is not connected.
* For the first register, SER is connected to PC1, for the next two, SER is connected to the QH' of the previous register.
* OE is connected to ground.
* RCLK is connected to PC3, all 3 connected.
* SRCLK is connected to PC2, all 3 connected.
* SRCLR is connected to VCC.
* For the first 2 registers, QH' is connected to the SER of the register after it, the third is not connected.
* QB-QG is connected to the LEDs, in the order mentioned above.
* QH is not connected.

<img width="263" alt="Screenshot 2025-05-14 at 2 24 19 pm" src="https://github.com/user-attachments/assets/dceb5c43-edf9-4b91-ad37-4d4e7489b037" />

The LED red wire is connected to the Q output of the shift registers.
The LED black wire is connected to ground via a resistor.
For red, white, green, blue, I use a 900-1000ohm resistor.
For purple, I use a 90ohm resistor.
For yellow, I use a 330ohm reistor.

For the button interrupt, 5V is connected to one rail. The other rail is connected to ground through a resistor.
PC0 is placed before the resistor, such that it is ground until the button is pressed and then it goes to 5V, interrupting on the rising edge.


