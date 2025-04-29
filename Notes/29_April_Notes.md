### Dart board/drinks tray
- Once you put the ball on the light sensor in the middle which indicates a start
- LEDs to indicate which go you are on
- We are controlling it with the STM32 which then provides the PWM1 and PWM2 via digital IO for the Pan-Tilt
- Use the integrated accelerometer and gyro in the STM32 for user input to the orientation of the tray
1. First go
   - balancing with no noise for 10 seconds
2. Second go
   - balancing with 20% gain for 10 seconds to simulate drunkeness
3. Third go
   - balancing with 50% gain


  - gain changes continuously 

- Sends a UART message once done/for hints
- Can use HAL to set up timer for PWM 


## Gameplan
1. Write code to get accelerometer and gyro connected from microcontroller to PWM to pantilt and get that working
2. Need logic for game progression
   - start logic
   - three goes/tries logic
   - 10 seconds logic
   - gain/noise logic
   - after every go, it returns to equilibrium 
3. Fail condition
4. Create a 'control box' to put microcontroller in
5. Create UART hints
