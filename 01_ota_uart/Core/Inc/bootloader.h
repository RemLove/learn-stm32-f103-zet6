#ifndef __BOOTLOADER_H__
#define __BOOTLOADER_H__
#include "usart.h"
#include "string.h"
/* 累计收到的字节数: 在 USART1 空闲中断回调里累加, main 循环打印观察
 * volatile: 中断与主循环共享, 防止编译器把每次读取优化掉 */
extern volatile int rx_count;
// extern int flash_erase_flag;

/* 上电后给上位机的升级时间窗(ms):
 * 窗口内每收到一个字节都会续期; 传输结束/本就没有升级请求,
 * 超过该时间才跳 APP —— 取代原来"固定 3 秒后无条件跳转" */
#define BTLD_UPDATE_WINDOW_MS 10000U

void Bootloader_Init(void);

/* APP 是否有效: 检查 0x08004000 处的初始栈顶是否落在 SRAM 范围 */
uint8_t Bootloader_AppValid(void);

void Bootloader_jumpToApp(void);

#endif /* __BOOTLOADER_H__ */
