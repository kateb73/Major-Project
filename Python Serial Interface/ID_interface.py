import serial
import struct
import time

PACKET_SIZE = 7 
SENTINEL_1 = 0xAA
SENTINEL_2 = 0x55
SOFTPOT = 0

def unpack_buffer(buffer):
    if len(buffer) < 7:  # Header (5) + data (2)
        return False, None, None, None
    sentinel1, sentinel2, message_type, data_length = struct.unpack('<BBBH', buffer[:5])
    if (sentinel1 != SENTINEL_1) or (sentinel2 != SENTINEL_2):
        return False, None, None, None
    if message_type == SOFTPOT and data_length == 2 and len(buffer) == 7:
        softpot_value = struct.unpack('<H', buffer[5:7])[0]
        return True, message_type, data_length, softpot_value
    return False, None, None, None

ser = serial.Serial('/dev/tty.usbmodem103', 115200, timeout=1)  # Adjust COM port
ser.flushInput()  # Clear input buffer
time.sleep(1)  # Wait for microcontroller to stabilize

buffer = bytearray()
while True:
    byte = ser.read(1)
    if not byte:
        continue

    buffer += byte

    # Keep only the last 2 bytes to check sentinel
    if len(buffer) >= 2:
        if buffer[-2] == SENTINEL_1 and buffer[-1] == SENTINEL_2:
            # Sentinel detected - now read remaining packet bytes
            remaining_len = PACKET_SIZE - 2
            rest = ser.read(remaining_len)
            if len(rest) == remaining_len:
                packet = buffer[-2:] + rest
                success, msg_type, data_len, value = unpack_buffer(packet)
                if success:
                    age = (value * 100) // 4095
                    slider_buffer = slider_buffer = [None] * 100

                    for i in range(len(slider_buffer)):
                        if i == age:
                            slider_buffer[i] = "|"
                        else:
                            slider_buffer[i] = "-"

                    print("<" + "".join(slider_buffer) + ">", f"  Age: {age}")
                else:
                    print("Invalid packet content")
            else:
                print("Incomplete packet after sentinel")
            buffer.clear()  # Reset buffer for next packet


