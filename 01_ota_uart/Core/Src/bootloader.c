#include "bootloader.h"

#define RX_BUFFER_SIZE 256
uint8_t rx_buffer[RX_BUFFER_SIZE];
volatile int rx_count = 0;
/* STM32F103zet6 Flash 总容量为 512K bootloader占用 16K app占用248k 下载区占用 248K */
#define APP_START_ADDRESS 0x08004000                      // 应用程序起始地址  bootloader占用 16K, 所以应用程序从 0x08004000 开始
#define APP_ADDR_END 0x08041FFF                           // 应用程序结束地址
#define APP_Reset_Handler_ADDRESS (APP_START_ADDRESS + 4) // 中断复位函数地址

#define BTLD_FLASH_PAGE_SIZE 2048U                  // STM32F103zet6 Flash 页大小为 2K
#define APP_PAGE_COUNT 124                          // 应用程序占用的页数 248K / 2K = 124
#define APP_SIZE (APP_PAGE_COUNT * BTLD_FLASH_PAGE_SIZE) // 应用程序占用的字节数 248K
/* 一页2048字节 半字写入2字节 上机位一包数据256字节 光标看当前是否为2048的倍数 是否为新的一页 新的一页->擦 否则->不擦 */
static uint32_t app_write_offset = 0; // app已写入字节数
// static uint8_t page_erased[APP_PAGE_COUNT]; // 记录已经擦除过的页数 每擦除一页 对应位置1

/* 当发送的字节数是计数时，写入只能半字写入（两个字节）可能会有遗留的字节，导致下次写入失败 */
static uint8_t last_byte_flag = 0; // 手上是否有字节
static uint8_t last_byte = 0;      // 手上字节是谁

void Bootloader_Init(void)
{
    HAL_UARTEx_ReceiveToIdle_IT(&huart1, (uint8_t *)rx_buffer, RX_BUFFER_SIZE);
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    uint16_t halfword = 0;
    uint16_t count = 0;
    if (huart->Instance == USART1)
    {
        rx_count += Size;
        // 合法性检查
        if (app_write_offset + Size > APP_SIZE)
        {
            // 越界了
            printf("error!\r\n");
            HAL_UARTEx_ReceiveToIdle_IT(&huart1, rx_buffer, RX_BUFFER_SIZE); // 先把退路铺好
            return;
        }
        // 解锁flash
        HAL_FLASH_Unlock();
        while (count < Size) // 拆分收到的字节
        {
            if (last_byte_flag == 0) // 如果手上没字节
            {
                last_byte = rx_buffer[count];
                last_byte_flag = 1;
                count++;
                continue;
            }
            // 如果手上有字节了 拼接一下
            halfword = (uint16_t)last_byte | (uint16_t)((uint16_t)rx_buffer[count] << 8);
            // 写之前检查是否需要擦除
            // 光标看当前是否为2048的倍数 是否为新的一页
            if (app_write_offset % BTLD_FLASH_PAGE_SIZE == 0) // 是新的一页并且没有越界
            {
                // 擦除
                FLASH_EraseInitTypeDef EraseInitStruct = {0};
                uint32_t PageError = 0;
                EraseInitStruct.TypeErase = FLASH_TYPEERASE_PAGES;                  // 页擦除
                EraseInitStruct.PageAddress = APP_START_ADDRESS + app_write_offset; // 擦除地址
                EraseInitStruct.NbPages = 1;                                        // 擦除的页数 1页
                if (HAL_FLASHEx_Erase(&EraseInitStruct, &PageError) != HAL_OK)
                {

                    printf("erase fail!\r\n");
                } // 擦除失败
                // 擦除完成 把对应擦除位图置1
                // page_erased[app_write_offset / BTLD_FLASH_PAGE_SIZE] |= 1 << (app_write_offset / BTLD_FLASH_PAGE_SIZE);
            }
            /*  写半字 */
            if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD,
                                  APP_START_ADDRESS + app_write_offset,
                                  (uint64_t)halfword) != HAL_OK)
            {
                printf("program fail! off=%u\r\n", (unsigned int)app_write_offset);
                break;
            }
            // 移动光标
            app_write_offset += 2;
            last_byte_flag = 0;
            count++;
        }

        // 上锁flash
        HAL_FLASH_Lock();
        // 再次开启接收
        HAL_UARTEx_ReceiveToIdle_IT(&huart1, (uint8_t *)rx_buffer, RX_BUFFER_SIZE);
    }
}

uint8_t Bootloader_AppValid(void)
{
    uint32_t app_sp = *(volatile uint32_t *)APP_START_ADDRESS;

    /* F103ZET6 的 SRAM 是 0x20000000~0x2000FFFF(64K):
     * 合法的 APP 镜像在这里存的是初始栈顶, 必然落在 SRAM 内;
     * 未烧写(全 0xFF)或被擦掉时读到 0xFFFFFFFF, 判为无效 */
    if ((app_sp < 0x20000000U) || (app_sp > 0x20010000U))
    {
        return 0;
    }
    return 1;
}

void Bootloader_jumpToApp(void)
{
    // 1.栈顶合法性检查: 无效就留在 bootloader 等重烧, 不能跳进野地址
    if (!Bootloader_AppValid())
    {
        return;
    }
    // 2.关闭中断
    __disable_irq();
    // 3.停掉 bootloader 自己的 SysTick, 免得跳转瞬间喂出一次 APP 还没准备好的中断
    SysTick->CTRL = 0U;
    SysTick->LOAD = 0U;
    SysTick->VAL = 0U;
    // 4.反初始化
    HAL_DeInit();
    // 5.设置主堆栈指针MSP
    __set_MSP(*(volatile uint32_t *)APP_START_ADDRESS);
    // 6.设置中断向量表偏移寄存器
    SCB->VTOR = APP_START_ADDRESS;
    // 7.恢复全局中断: APP 的 HAL_Delay 依赖 SysTick 中断, PRIMASK 必须清零
    __enable_irq();
    // 8.跳转到应用程序的复位向量地址
    void (*app_reset_handler)(void) = (void (*)(void))(*(volatile uint32_t *)APP_Reset_Handler_ADDRESS);
    app_reset_handler();
}
