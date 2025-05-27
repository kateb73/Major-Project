#include "stm32f303xc.h"
#include "serial.h"
#include "config.h"
#include <string.h>
#include <stdbool.h>

/* Buffer size macros */
#define RX_BUFFER_SIZE 64
#define RX_QUEUE_SIZE 2
#define TX_BUFFER_SIZE 128

/*------------------------------------------------
    SerialPort structure definition.
    This structure holds the USART instance, its associated GPIO port,
    and other configuration parameters.
------------------------------------------------*/
struct _SerialPort {
    USART_TypeDef *UART;
    GPIO_TypeDef *GPIO;
    volatile uint32_t MaskAPB2ENR;
    volatile uint32_t MaskAPB1ENR;
    volatile uint32_t MaskAHBENR;
    volatile uint32_t SerialPinModeValue;
    volatile uint32_t SerialPinSpeedValue;
    volatile uint32_t SerialPinAlternatePinValueLow;
    volatile uint32_t SerialPinAlternatePinValueHigh;
    void (*completion_function)(uint32_t);
    void (*rx_completion_function)(uint8_t *buffer, uint32_t length);
};

/*------------------------------------------------
    USART1_PORT configuration (adjust these values for your hardware)
------------------------------------------------*/
SerialPort USART1_PORT = {
    USART1,
    GPIOC,
    RCC_APB2ENR_USART1EN,
    0x00,
    RCC_AHBENR_GPIOCEN,
    0xA00,
    0xF00,
    0x770000,
    0x00,
    0x00
};

/* Configurable RX terminator (moved outside USE_INTERRUPT block) */
static volatile uint8_t rx_terminator = '#';

#ifdef USE_INTERRUPT
/* Transmission (TX) variables */
static volatile uint8_t tx_buffer_interrupt[TX_BUFFER_SIZE];
static volatile uint32_t tx_head = 0, tx_tail = 0, tx_count = 0, tx_total_sent = 0;

/* Reception (RX) double-buffering arrays */
static volatile uint8_t rx_buffer_a_data[RX_BUFFER_SIZE];
static volatile uint8_t rx_buffer_b_data[RX_BUFFER_SIZE];
static volatile uint8_t *rx_active_buffer = rx_buffer_a_data;
static volatile uint8_t *rx_inactive_buffer = rx_buffer_b_data;
static volatile uint32_t rx_index_interrupt = 0;

/* RX message queue */
volatile uint8_t rx_queue[RX_QUEUE_SIZE][RX_BUFFER_SIZE];
volatile uint32_t rx_queue_length[RX_QUEUE_SIZE] = {0};
volatile int rx_queue_count = 0;
volatile int rx_queue_write_index = 0;
volatile int rx_queue_read_index = 0;

/* Debug counter (for testing purposes) */
volatile int rx_message_enqueued = 0;

/* Flag to indicate if an RX buffer overflow has occurred */
volatile bool rx_overflow = false;
#endif

/*------------------------------------------------
    SerialSetRxTerminator
    - Configures the character that will be used to terminate incoming serial messages.
    - This function modifies the global `rx_terminator` variable, which is checked in both
      polling and interrupt-based reception functions.
    - This allows the application layer to choose a custom message end marker (e.g., '#', '\n').
------------------------------------------------*/
void SerialSetRxTerminator(uint8_t term)
{
    rx_terminator = term;
}

/*------------------------------------------------
    SerialInitialise
    - Initializes a SerialPort for use.
    - This function:
        1. Saves the pointer to a TX completion callback (optional).
        2. Enables the peripheral clocks for power, SYSCFG, and the GPIO port.
        3. Configures GPIO pins for alternate function mode, speed, and AF mapping.
        4. Enables the USART peripheral clock.
        5. Sets the baud rate (currently hardcoded for 115200).
        6. Enables the USART transmitter, receiver, and the USART module.
        7. If interrupt mode is enabled, sets up the RX interrupt and enables NVIC.
------------------------------------------------*/
void SerialInitialise(uint32_t baudRate, SerialPort *serial_port, void (*completion_function)(uint32_t))
{
    serial_port->completion_function = completion_function;

    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    RCC->AHBENR |= serial_port->MaskAHBENR;

    /*
    serial_port->GPIO->MODER = serial_port->SerialPinModeValue;
    serial_port->GPIO->OSPEEDR = serial_port->SerialPinSpeedValue;
    */

    GPIO_TypeDef *GPIOx = serial_port->GPIO;

    // 1) Clear PC4 & PC5 mode bits
    GPIOx->MODER   &= ~((0x3 << (4*2)) | (0x3 << (5*2)));
    // 2) Set PC4 & PC5 to Alternate-Function mode (10)
    GPIOx->MODER   |=  ((0x2 << (4*2)) | (0x2 << (5*2)));

    // 3) Clear PC4 & PC5 speed bits
    GPIOx->OSPEEDR &= ~((0x3 << (4*2)) | (0x3 << (5*2)));
    // 4) Set PC4 & PC5 speed from SerialPinSpeedValue
    GPIOx->OSPEEDR |=   (serial_port->SerialPinSpeedValue
                       & ((0x3 << (4*2)) | (0x3 << (5*2))));

    serial_port->GPIO->AFR[0] |= serial_port->SerialPinAlternatePinValueLow;
    serial_port->GPIO->AFR[1] |= serial_port->SerialPinAlternatePinValueHigh;

    RCC->APB1ENR |= serial_port->MaskAPB1ENR;
    RCC->APB2ENR |= serial_port->MaskAPB2ENR;

    /* For a baud rate of 115200 (assumed default) */
    uint16_t *baud_rate_config = (uint16_t *)&serial_port->UART->BRR;
    *baud_rate_config = 0x1A1;

    serial_port->UART->CR1 |= USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;

#ifdef USE_INTERRUPT
    serial_port->UART->CR1 |= USART_CR1_RXNEIE;
    NVIC_SetPriority(USART1_IRQn, 1);
    NVIC_EnableIRQ(USART1_IRQn);
#endif
}

/*------------------------------------------------
    SerialOutputChar
    - Sends a single character using polling (blocking) mode.
    - Waits until the transmit register is empty (TXE = 1).
    - Then writes the character to the transmit data register (TDR).
------------------------------------------------*/
void SerialOutputChar(uint8_t data, SerialPort *serial_port)
{
    while ((serial_port->UART->ISR & USART_ISR_TXE) == 0) {}
    serial_port->UART->TDR = data;
}

#ifdef USE_INTERRUPT

/*------------------------------------------------
    SerialOutputString (Interrupt Mode)
    - Sends a null-terminated string asynchronously via USART using a circular TX buffer.
    - Writes the string to the TX buffer while interrupts are disabled.
    - If transmission is idle, manually kick-starts it by writing the first character.
    - Enables the TXE interrupt to handle the rest via ISR.
------------------------------------------------*/
void SerialOutputString(uint8_t *pt, SerialPort *serial_port)
{
    __disable_irq();
    while (*pt)
    {
        if (tx_count < TX_BUFFER_SIZE)
        {
            tx_buffer_interrupt[tx_head] = *pt;
            tx_head = (tx_head + 1) % TX_BUFFER_SIZE;
            tx_count++;
            tx_total_sent++;
        }
        pt++;
    }
    if (!(serial_port->UART->CR1 & USART_CR1_TXEIE))
    {
        if (serial_port->UART->ISR & USART_ISR_TXE)
        {
            serial_port->UART->TDR = tx_buffer_interrupt[tx_tail];
            tx_tail = (tx_tail + 1) % TX_BUFFER_SIZE;
            tx_count--;
        }
        serial_port->UART->CR1 |= USART_CR1_TXEIE;
    }
    __enable_irq();
}
#else
/*------------------------------------------------
    SerialOutputString (Polling Mode)
    - Sends a null-terminated string using polling (blocking) mode.
    - Sends characters one-by-one via `SerialOutputChar`.
    - Calls the TX completion callback (if any) once done.
------------------------------------------------*/
void SerialOutputString(uint8_t *pt, SerialPort *serial_port)
{
    uint32_t counter = 0;
    while (*pt)
    {
        SerialOutputChar(*pt, serial_port);
        counter++;
        pt++;
    }
    if (serial_port->completion_function)
    {
        serial_port->completion_function(counter);
    }
}
#endif

void SerialOutputBuffer(uint8_t *buffer, uint16_t buffer_length, SerialPort *serial_port) {
	uint32_t counter = 0;

	while(counter < buffer_length) {
		SerialOutputChar(*buffer, serial_port);
		counter++;
		buffer++;
	}

	// This code was added as the python reading program was not picking
	//  up the next sentinel properly. This should be removed when the
	//  python code is fixed.
	uint8_t complete_buffer = '\0';
	SerialOutputChar(&complete_buffer, serial_port);

//	if (serial_port->completion_function != 0x00)
//		serial_port->completion_function(counter);
}


/*------------------------------------------------
    SerialInputChar
    - Blocking function that waits for a character to arrive on RX line.
    - Reads the received character from the RDR register and returns it.
------------------------------------------------*/
uint8_t SerialInputChar(SerialPort *serial_port)
{
    while ((serial_port->UART->ISR & USART_ISR_RXNE) == 0) {}
    return (uint8_t)(serial_port->UART->RDR & 0xFF);
}
/*------------------------------------------------
    SerialInputString
    - Receives characters one-by-one until the RX terminator is detected or buffer is nearly full.
    - Echoes received characters back (optional for terminal visibility).
    - Appends null terminator to mark string end.
    - If a receive callback is registered, calls it with the received string and its length.
------------------------------------------------*/
void SerialInputString(uint8_t *buffer, uint32_t buffer_size, SerialPort *serial_port)
{
    uint32_t i = 0;
    uint8_t ch;
    do {
        ch = SerialInputChar(serial_port);
        if (ch != rx_terminator && i < (buffer_size - 1)) {
            buffer[i++] = ch;
            SerialOutputChar(ch, serial_port);    // echo back, but skip the terminator
        }
    } while (ch != rx_terminator);

    buffer[i] = '\0';

    if (serial_port->rx_completion_function) {
        serial_port->rx_completion_function(buffer, i);
    }
}

/*------------------------------------------------
    SerialSetRxCompletionCallback
    - Registers a function pointer that will be called whenever a full RX message is received.
    - Works in both polling and interrupt-driven reception modes.
------------------------------------------------*/
void SerialSetRxCompletionCallback(SerialPort *serial_port, void (*rx_callback)(uint8_t *buffer, uint32_t length))
{
    serial_port->rx_completion_function = rx_callback;
}


/*------------------------------------------------
    SerialFlush
    - Resets the interrupt-based RX state to a clean initial state.
    - Clears active and queued messages.
    - Use this before or after receiving to prevent stale data.
------------------------------------------------*/
void SerialFlush(void)
{
#ifdef USE_INTERRUPT
    rx_index_interrupt = 0;
    rx_queue_count = 0;
    rx_queue_read_index = 0;
    rx_queue_write_index = 0;
    rx_overflow = false;
#endif
}

#ifdef USE_INTERRUPT
/*------------------------------------------------
    SerialHandleReception
    - Handles a single character received via USART interrupt.
    - Checks for errors (e.g., overrun) and clears them.
    - Accumulates characters into a double-buffered RX array.
    - When a full message is detected (via terminator or full buffer), it:
        1. Null-terminates the message.
        2. Queues it into a message ring buffer.
        3. Calls the RX completion callback with the message.
        4. Swaps the active/inactive buffers for next message.
------------------------------------------------*/
void SerialHandleReception(SerialPort *serial_port)
{
    if (serial_port->UART->ISR & USART_ISR_ORE)
    {
        volatile uint8_t clear = serial_port->UART->RDR;  /* clear overrun error */
        rx_overflow = true;
        return;
    }
    if (serial_port->UART->ISR & USART_ISR_RXNE)
    {
        // as chars are received, they are stored in rx_active_buffer
        uint8_t ch = (uint8_t)(serial_port->UART->RDR & 0xFF);

        // Check if we've received the terminator character or filled the buffer
        if ((ch == rx_terminator) || (rx_index_interrupt >= (RX_BUFFER_SIZE - 1)))
        {
            // terminate the string in the active buffer
            rx_active_buffer[rx_index_interrupt] = '\0';
            uint32_t length = rx_index_interrupt;

            // enqueue the terminated message into the circular RX queue
            if (rx_queue_count < RX_QUEUE_SIZE)
            {
                memcpy((void*)rx_queue[rx_queue_write_index], (void*)rx_active_buffer, length + 1);
                rx_queue_length[rx_queue_write_index] = length;

                /* ← invoke the user callback with the new message */
                // The registered callback (if any) is called here to notify the application
                // that a full message has been received and is ready for processing
                if (serial_port->rx_completion_function) {
                    serial_port->rx_completion_function(
                        (uint8_t*)rx_queue[rx_queue_write_index],
                        length
                    );
                }

                // Update write index and queue count for next message
                rx_queue_write_index = (rx_queue_write_index + 1) % RX_QUEUE_SIZE;
                rx_queue_count++;
                rx_message_enqueued++;
            }
            else
            {
                // Queue overflow occurred — signal overflow
                rx_overflow = true;
            }

            // Double-buffering swap:
            // The now-filled buffer becomes the "inactive" one (ready for later reuse),
            // and the inactive buffer becomes the "active" one (ready to collect the next message).
            volatile uint8_t *temp = rx_active_buffer;
            rx_active_buffer = rx_inactive_buffer;
            rx_inactive_buffer = temp;

            // Reset the index for the new message in the now-active buffer
            rx_index_interrupt = 0;
        }
        else if (rx_index_interrupt < (RX_BUFFER_SIZE - 1))
        {
            // Continue storing incoming characters into the active buffer
            rx_active_buffer[rx_index_interrupt++] = ch;
        }
    }
}


/*------------------------------------------------
    SerialHandleTransmission
    - Handles transmission of the next byte when TXE is set.
    - Called from the USART ISR.
    - Sends characters from the TX circular buffer.
    - Once all characters are sent, disables TXE interrupt.
    - Calls TX completion callback (if registered).
------------------------------------------------*/
void SerialHandleTransmission(SerialPort *serial_port)
{
    if ((serial_port->UART->ISR & USART_ISR_TXE) && (serial_port->UART->CR1 & USART_CR1_TXEIE))
    {
        if (tx_count > 0)
        {
            serial_port->UART->TDR = tx_buffer_interrupt[tx_tail];
            tx_tail = (tx_tail + 1) % TX_BUFFER_SIZE;
            tx_count--;
        }
        else
        {
            serial_port->UART->CR1 &= ~USART_CR1_TXEIE;
            if (serial_port->completion_function)
            {
                serial_port->completion_function(tx_total_sent);
            }
            tx_total_sent = 0;
        }
    }
}

/*------------------------------------------------
    USART1_EXTI25_IRQHandler
    - Interrupt Service Routine for USART1.
    - Registered in the startup vector table.
    - Delegates work to SerialHandleReception and SerialHandleTransmission.
------------------------------------------------*/

volatile uint32_t usart1_irq_count = 0;

void USART1_EXTI25_IRQHandler(void)
{
	usart1_irq_count++;
    SerialHandleReception(&USART1_PORT);
    SerialHandleTransmission(&USART1_PORT);
}
#endif
