#include "serialise.h"
#include "serial.h"

// Function to pack data into a buffer for transmission
uint16_t pack_buffer(uint8_t *buffer, MessageType message_type, Data *data) {
    Header header = {SENTINEL_1, SENTINEL_2, message_type, 0};
    uint16_t buffer_idx = 0;
    uint16_t data_length = 0;

    switch (message_type) {
        case SOFTPOT:
            data_length = sizeof(uint16_t);
            break;
        case COLOUR_VALUES:
            data_length = sizeof(ColourValues);
            break;
        case GENERAL_MSG:
        	data_length = sizeof(uint16_t);
    }

    header.data_length = data_length;

    // Copy header to buffer
    memcpy(buffer, &header, sizeof(Header));
    buffer_idx += sizeof(Header);

    // Copy data to buffer
    memcpy(buffer + buffer_idx, data, data_length);
    buffer_idx += sizeof(data);

    return buffer_idx;
}

void send_message(uint16_t msg_code) {
	Data message;
	uint8_t msg_data_packet_buffer[sizeof(Header) + sizeof(uint16_t)] = {0};
	message.msg_code = msg_code;

	uint16_t msg_data_buffer_length = pack_buffer(msg_data_packet_buffer, GENERAL_MSG, &message);

	SerialOutputBuffer(msg_data_packet_buffer, msg_data_buffer_length, &USART1_PORT);
}



