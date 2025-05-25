#ifndef SERIALISE_HEADER

#include <stdint.h>
#include <string.h>
#include <stdbool.h>

// Constants
#define SENTINEL_1 0xAA
#define SENTINEL_2 0x55

typedef enum {
    SOFTPOT = 0,
    COLOUR_VALUES = 1,
	GENERAL_MSG = 2,
} MessageType;

typedef struct {
	uint8_t r;
	uint8_t g;
	uint8_t b;
} ColourValues;

typedef union {
	uint16_t softpot_value;
	uint16_t msg_code;
    ColourValues colour_values;
} Data;

// Header structure
#pragma pack(push, 1)
typedef struct {
    uint8_t sentinel1;
    uint8_t sentinel2;
    MessageType message_type;
    uint16_t data_length;
} Header;
#pragma pack(pop)


uint16_t pack_buffer(uint8_t *buffer, MessageType message_type, Data *data);
void send_message(uint16_t msg_code);

#endif
