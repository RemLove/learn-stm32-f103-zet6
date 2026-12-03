#include "bootloader.h"

#define RX_BUFFER_SIZE 256
uint8_t rx_buffer[RX_BUFFER_SIZE];
volatile int rx_count = 0;

void Bootloader_Init(void)
{
    HAL_UARTEx_ReceiveToIdle_IT(&huart1, (uint8_t *)rx_buffer, RX_BUFFER_SIZE);
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance == USART1)
    {
        rx_count += Size;
        // printf("Received %d bytes: ", rx_count);
        memset(rx_buffer, 0, RX_BUFFER_SIZE); // Clear the buffer after processing
        HAL_UARTEx_ReceiveToIdle_IT(&huart1, (uint8_t *)rx_buffer, RX_BUFFER_SIZE);
    }
}
