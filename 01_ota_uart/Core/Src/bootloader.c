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
        /* 这里先不做 memset:
         * 1) 下一次 ReceiveToIdle 会把新数据从 rx_buffer[0] 开始覆盖, 不需要清
         * 2) 写 OTA 解析时必须在这里读取 rx_buffer[0..Size-1] 再重挂接收,
         *    先 memset 就把刚收到的固件数据抹掉了 */
        HAL_UARTEx_ReceiveToIdle_IT(&huart1, (uint8_t *)rx_buffer, RX_BUFFER_SIZE);
    }
}
