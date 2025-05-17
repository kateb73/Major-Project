#include "uart.h"
#include "stm32f303xc.h"
#include <stdlib.h>
#include <string.h>

// Initial size of the RX buffer (can grow dynamically)
#define UART_RX_BUFFER_INITIAL_SIZE 128
// Initial size of the TX buffer (can grow dynamically)
#define UART_TX_BUFFER_INITIAL_SIZE 256

// RX BUFFER VARIABLES

// Pointer to the live buffer that stores incoming characters
static char *rx_buffer = NULL;
// Pointer to a "safe" buffer that stores the last complete message (used outside interrupts)
static char *rx_buffer_safe = NULL;
// The current size (capacity) of the rx_buffer
static size_t rx_capacity = 0;
// The index (position) of the next write in rx_buffer; volatile because used in interrupts
static volatile size_t rx_index = 0;

// TX BUFFER VARIABLES

// Pointer to the TX buffer that stores characters to be sent out
static char *tx_buffer = NULL;
// The current size (capacity) of the tx_buffer
static size_t tx_capacity = 0;
// The position in the buffer where we read the next character to transmit
static volatile size_t tx_read_pos = 0;
// The position in the buffer where we write the next character to send
static volatile size_t tx_write_pos = 0;
// A flag to indicate if a transmission is currently ongoing (non-zero = busy)
static volatile int tx_busy = 0;

// CALLBACK FUNCTION POINTER

// Function pointer for the callback that is called when a full message is received
static void (*uart_rx_callback)(const char*, size_t) = NULL;

// INTERNAL FUNCTION DECLARATIONS

static void UART1_GPIO_Config(void);          // Setup GPIO pins for UART
static void UART1_Peripheral_Config(void);    // Configure UART hardware
static void UART1_Interrupt_Config(void);     // Enable UART interrupts
static void UART1_Buffer_Init(void);          // Initialise TX and RX buffers
static void UART1_Handle_RX_Char(char c);     // Handle a received character
static void UART1_Start_TX(void);             // Start transmission if not busy

// UART INIT

// Initialises UART with the user's message callback function
void UART1_Init(void (*rx_callback)(const char *msg, size_t len)) {
    uart_rx_callback = rx_callback;           // Save the user's callback
    UART1_GPIO_Config();                      // Set up GPIO pins for UART
    UART1_Peripheral_Config();                // Configure UART hardware
    UART1_Interrupt_Config();                 // Enable interrupts
    UART1_Buffer_Init();                      // Set up memory buffers
}

// GPIO INIT

// Sets up the GPIO pins for USART1 (TX/RX on PC4 and PC5)
static void UART1_GPIO_Config(void) {
    RCC->AHBENR |= RCC_AHBENR_GPIOCEN;        // Enable clock for GPIOC
    GPIOC->MODER |= 0xA00;                    // Set PC4 and PC5 to Alternate Function mode
    GPIOC->AFR[0] |= 0x770000;                // Assign AF7 (USART1) to PC4 and PC5
    GPIOC->OSPEEDR |= 0xF00;                  // Set high speed for PC4 and PC5
}

// UART PERIPHERAL INIT

// Set baud rate and enable TX, RX, USART, and RX interrupts
static void UART1_Peripheral_Config(void) {
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;     // Enable USART1 peripheral
    USART1->BRR = 0x1A1;                       // Set baud rate (hardcoded here)
    USART1->CR1 |= USART_CR1_RE               // Enable receiver
                 | USART_CR1_TE               // Enable transmitter
                 | USART_CR1_UE               // Enable USART
                 | USART_CR1_RXNEIE;          // Enable RX interrupt
}

// INTERRUPT INIT

// Enable USART1 interrupt in NVIC (nested vector interrupt controller)
static void UART1_Interrupt_Config(void) {
    NVIC_SetPriority(USART1_IRQn, 1);         // Set priority of the interrupt
    NVIC_EnableIRQ(USART1_IRQn);              // Enable USART1 interrupt
}

// BUFFER INIT

// Allocates initial RX and TX buffers and resets indexes
static void UART1_Buffer_Init(void) {
    rx_capacity = UART_RX_BUFFER_INITIAL_SIZE;
    rx_buffer = malloc(rx_capacity);          // Allocate memory for RX buffer
    rx_buffer_safe = NULL;                    // No safe buffer yet
    rx_index = 0;                             // Start writing at beginning

    tx_capacity = UART_TX_BUFFER_INITIAL_SIZE;
    tx_buffer = malloc(tx_capacity);          // Allocate memory for TX buffer
    tx_read_pos = tx_write_pos = 0;           // TX buffer is empty
    tx_busy = 0;                              // Not currently sending
}

// SEND STRING FUNCTION

// Sends via UART, expanding the buffer if needed
void UART1_SendString(const char *str) {
    if (!tx_buffer) return;                   // Abort if buffer is uninitialised

    size_t len = strlen(str);                 // Get string length

    __disable_irq();                          // Disable interrupts during critical section
    for (size_t i = 0; i < len; i++) {
        size_t next_pos = (tx_write_pos + 1) % tx_capacity;

        // If the buffer is full, allocate more space
        if (next_pos == tx_read_pos) {
            size_t new_capacity = tx_capacity * 2;
            char *new_buffer = malloc(new_capacity);
            if (!new_buffer) {
                __enable_irq();               // Re-enable IRQs before exiting
                return;
            }

            // Copy data from old buffer into new, linear layout
            size_t j = 0;
            for (size_t k = tx_read_pos; k != tx_write_pos; k = (k + 1) % tx_capacity) {
                new_buffer[j++] = tx_buffer[k];
            }

            tx_read_pos = 0;
            tx_write_pos = j;

            free(tx_buffer);                  // Free old buffer
            tx_buffer = new_buffer;           // Replace with new buffer
            tx_capacity = new_capacity;

            next_pos = (tx_write_pos + 1) % tx_capacity; // Recalculate position
        }

        tx_buffer[tx_write_pos] = str[i];     // Add character to buffer
        tx_write_pos = next_pos;              // Advance write index
    }

    if (!tx_busy) {
        tx_busy = 1;                          // Mark TX as busy
        USART1->CR1 |= USART_CR1_TXEIE;       // Enable TX interrupt
    }
    __enable_irq();                           // Re-enable interrupts
}

// READ INTO RX BUFFER

// Called by ISR when new character is received
static void UART1_Handle_RX_Char(char c) {
    // If buffer is full, try to grow it
    if (rx_index >= rx_capacity - 1) {
        size_t new_capacity = rx_capacity * 2;
        char *temp = realloc(rx_buffer, new_capacity);
        if (!temp) {
            rx_index = 0;                     // Reset if realloc fails
            return;
        }
        rx_buffer = temp;
        rx_capacity = new_capacity;
    }

    rx_buffer[rx_index++] = c;                // Add character to buffer

    // If message is complete (newline), terminate and call callback
    if (c == '\n' || c == '\r') {
        rx_buffer[rx_index] = '\0';           // Null-terminate string

        free(rx_buffer_safe);                 // Free old safe buffer
        rx_buffer_safe = strdup(rx_buffer);   // Copy new complete message to safe buffer

        // Call user callback with message and length
        if (rx_buffer_safe && uart_rx_callback)
            uart_rx_callback(rx_buffer_safe, rx_index);

        rx_index = 0;                         // Reset index for next message
    }
}

// SEND TX BUFFER

// Sends one character if possible, disables TX interrupt if done
static void UART1_Start_TX(void) {
    if (tx_read_pos != tx_write_pos) {
        USART1->TDR = tx_buffer[tx_read_pos]; // Send next character
        tx_read_pos = (tx_read_pos + 1) % tx_capacity;
    } else {
        USART1->CR1 &= ~USART_CR1_TXEIE;      // No more to send, disable TX interrupt
        tx_busy = 0;                           // Mark TX as idle
    }
}

// UART INTERRUPT HANDLER

// Interrupt service routine triggered on UART events
void USART1_IRQHandler(void) {
    // RX interrupt: a character has arrived
    if (USART1->ISR & USART_ISR_RXNE) {
        char c = USART1->RDR;                 // Read received character
        UART1_Handle_RX_Char(c);              // Process it
    }

    // TX interrupt: ready to send next character
    if ((USART1->ISR & USART_ISR_TXE) && (USART1->CR1 & USART_CR1_TXEIE)) {
        UART1_Start_TX();                     // Send next character
    }

    // Clear framing or overrun errors (optional but good practice)
    if (USART1->ISR & (USART_ISR_FE | USART_ISR_ORE)) {
        USART1->ICR |= USART_ICR_FECF | USART_ICR_ORECF;
    }
}
