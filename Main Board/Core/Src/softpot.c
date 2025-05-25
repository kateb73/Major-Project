#include "initialise.h"
#include "stm32f3xx.h"
#include "serialise.h"
#include "timer.h"
#include "serial.h"


void softpot_serial(uint16_t adc_val) {
    Data softpot_data;
    uint8_t softpot_data_packet_buffer[7] = {0};
    softpot_data.softpot_value = adc_val;

    uint16_t softpot_data_buffer_length = pack_buffer(softpot_data_packet_buffer, SOFTPOT, &softpot_data);

    //HAL_GPIO_TogglePin(GPIOE, LD4_Pin);
    SerialOutputBuffer(softpot_data_packet_buffer, softpot_data_buffer_length, &USART1_PORT);
}

void check_age(void) {
	uint16_t value = ADC_read();
	softpot_serial(value);

	// Map ADC value to age
	last_age = (value * 100) / 4095;

	delay_ms(250);
}
