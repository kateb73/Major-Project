#include "main.h"
#include "l3gd20.h"  // Include the L3GD20 gyroscope header file

SPI_HandleTypeDef hspi1;
PCD_HandleTypeDef hpcd_USB_FS;

/* Function Prototypes */
static void MX_GPIO_Init(void);
static void MX_SPI1_Init(void);
static void MX_USB_PCD_Init(void);

void setupPA4_NSS(void);
void setupPA5_SCK(void);
void setupPA6_MISO(void);
void setupPA7_MOSI(void);

int main(void)
{
    /* Initialize the HAL Library */
    HAL_Init();

    /* Configure the system clock */
    SystemClock_Config();

    /* Initialize GPIO pins manually for SPI1 */
    setupPA4_NSS();  // Initialize PA4 for NSS (Slave Select)
    setupPA5_SCK();  // Initialize PA5 for SCK (Clock)
    setupPA6_MISO(); // Initialize PA6 for MISO (Master In Slave Out)
    setupPA7_MOSI(); // Initialize PA7 for MOSI (Master Out Slave In)

    /* Initialize SPI1 (SPI initialization already done) */
    MX_SPI1_Init();

    /* Initialize all configured peripherals */
    MX_USB_PCD_Init();
    MX_GPIO_Init();

    /* Initialize L3GD20 Gyroscope */
    L3GD20_Init(L3GD20_INIT_DEFAULT);  // Pass configuration value (adjust as needed)

    /* Infinite loop */
    while (1)
    {
        float gyroData[3];

        /* Read angular velocity data from L3GD20 */
        L3GD20_ReadXYZAngRate(gyroData);  // Read the X, Y, Z angular velocity

        // Use the gyroData here. For now, you can print or process the data.
        // Example: Print the data or check if certain thresholds are crossed.

        HAL_Delay(100);  // Delay to prevent overloading the I2C/SPI interface with too many requests
    }
}

/* SPI1 Initialization Function */
static void MX_SPI1_Init(void)
{
    hspi1.Instance = SPI1;
    hspi1.Init.Mode = SPI_MODE_MASTER;
    hspi1.Init.Direction = SPI_DIRECTION_2LINES;
    hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
    hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
    hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
    hspi1.Init.NSS = SPI_NSS_SOFT;
    hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_4;
    hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
    hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
    hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
    hspi1.Init.CRCPolynomial = 7;
    if (HAL_SPI_Init(&hspi1) != HAL_OK)
    {
        Error_Handler();
    }
}

/* Manual GPIO Initialization for SPI1 Pins (PA4, PA5, PA6, PA7) */
void setupPA4_NSS(void) { /* Configuration for NSS (PA4) */ }
void setupPA5_SCK(void) { /* Configuration for SCK (PA5) */ }
void setupPA6_MISO(void) { /* Configuration for MISO (PA6) */ }
void setupPA7_MOSI(void) { /* Configuration for MOSI (PA7) */ }

/* System Clock Configuration Function */
void SystemClock_Config(void) { /* Configure system clock */ }

/* GPIO Initialization Function */
static void MX_GPIO_Init(void) { /* GPIO initialization */ }

/* Error Handler */
void Error_Handler(void)
{
    __disable_irq();
    while (1)
    {
    }
}
