![image](https://github.com/user-attachments/assets/f0699d03-0d40-4807-bcc0-1cf1df473e84)![image](https://github.com/user-attachments/assets/e7ddc67f-5771-4b36-9da6-6d64edea39b8)## MTRX Lab Major Project

## Date - 29/04/2025

### Present:
Kate Brenner, George Mason, James Blissett, Connor Sinn, Charlie Bishop

### Previous Meeting:
- Decided on theme, modules, components, sensors and actuators
- Split up modules to different group members


### Actions:

- The Rose hotel (Michael's favourite)


#### ID Check :
Cross beam sensor across a physical model of the doorway
-	If token passes cross beam and ID not checked, red LEDs flash, piezo buzzer sounds alarm
-	If checked, green LEDs flash, positive sound sent (?), UART message “Welcome Champion! Come on in and try your luck on the pokies!” is sent


Age check:
-	Use soft flexible potentiometer as finger-slider for age 0-100
-	If age>=18, age_check = pass
-	If age<18, age_check=fail

Intoxication check:
-	Cognitive game – scan three colours in correct order
-	Uses LDR colour sensor, scan 3 colours in order, setting drunk_check = pass upon completion

##### Modules :
- Timer to select period
- UART
- ADC
- Digital I/O

#### Changed from dart board to carrying drink tray :
- On button to start it up --> only works after the id check
- Carrying a tray of drinks
- Ball is the drink
- Noise gets added each time
- First time is no noise, second time more noise, third time even more noise
- You control the board/tray by tilting your microcontroller (inbuilt gyro and accelerometer)

##### Modules :
- Gyros
- Servo/Motor --> PWM

#### Pokies:
- global variable called 'dartboard_check_completed'
 - initialised to zero, set to 1 once completed
 - if = 0, will always have fail condition
 - if = 1, will have possibility of winning
 - once pokies button is pressed, it spins
- once pokies machine is successful, chest will open
- before pokies start working, after a couple tries, uart gives helpful hints --> says 'get drunk first' --> 'internal monologue'
- Do we have a motor that goes around 360 degrees?

##### Modules :
- ADC
- Servo/Motor --> PWM


### Goals for Next Meeting
- Work on each section


### Next Meeting Date:
05/04/25
