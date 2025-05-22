#ifndef FOR_DRINKS_HEADER
#define FOR_DRINKS_HEADER

//initialise gpioc
void initialiseGPIOC(void);

//check id flag
uint8_t checkIDFlag(void);

//send message
void sendMessage(int message_number); //supports messages 1,2,3

#endif
