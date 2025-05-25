import serial
import struct
import time
from enum import Enum

PACKET_SIZE = 7 
SENTINEL_1 = 0xAA
SENTINEL_2 = 0x55


class MessageType(Enum):
    SOFTPOT = 0
    COLOUR_VALUES = 1
    GENERAL_MSG = 2

def receive_and_unpack_buffer(ser):
    # Wait for the sentinel bytes
    while True:
        byte = ser.read(1)
        if byte == bytes([SENTINEL_1]):
            byte = ser.read(1)
            if byte == bytes([SENTINEL_2]):
                break

    # Read the remaining header bytes
    header_length = 3
    header_buffer = ser.read(header_length)
    header_buffer = bytes([SENTINEL_1, SENTINEL_2]) + header_buffer

    # Check the entire header was loaded
    if len(header_buffer) < 5:
        return None, None

    # unpack the header
    sentinel1, sentinel2, message_type, data_length = struct.unpack('<BBBH', header_buffer[:5])

    # double check the header
    if sentinel1 != SENTINEL_1 or sentinel2 != SENTINEL_2:
        return None, None

    # Read the data based on the data length specified in the header
    data_buffer = ser.read(data_length)
    return MessageType(message_type), data_buffer

ser = serial.Serial('/dev/tty.usbmodem103', 115200, timeout=1)  # Adjust COM port
ser.flushInput()  # Clear input buffer
time.sleep(1)  # Wait for microcontroller to stabilize

while True:
    message_type, data_buffer = receive_and_unpack_buffer(ser)
    if message_type == MessageType.SOFTPOT:
        value = struct.unpack('<H', data_buffer)[0]

        age = (value * 100) // 4095
        slider_buffer = slider_buffer = [None] * 100

        for i in range(len(slider_buffer)):
            if i == age:
                slider_buffer[i] = "|"
            else:
                slider_buffer[i] = "-"

        print("<" + "".join(slider_buffer) + ">", f"  Age: {age}")
    elif message_type == MessageType.GENERAL_MSG:
        value = struct.unpack('<H', data_buffer)[0]

        if value == 1:
            print("General message received: 1")
        elif value == 2:  
            print("General message received: 2")
        elif value == 3:
            print("General message received: 3")


