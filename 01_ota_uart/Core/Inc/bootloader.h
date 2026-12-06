#ifndef __BOOTLOADER_H__
#define __BOOTLOADER_H__
#include "usart.h"

/* 累计收到的字节数: 在 USART1 空闲中断回调里累加, main 循环打印观察
 * volatile: 中断与主循环共享, 防止编译器把每次读取优化掉 */
extern volatile int rx_count;

void Bootloader_Init(void);

#endif /* __BOOTLOADER_H__ */
