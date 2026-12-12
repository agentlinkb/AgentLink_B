#ifndef __HARDWARE_H__
#define __HARDWARE_H__

#include "ch32h417.h"

/* LED 引脚定义 (示例: PA0 为 V3F 控制, PA1 为 V5F 控制) */
#define LED_V3F_PIN   GPIO_Pin_0
#define LED_V3F_PORT  GPIOA

#define LED_V5F_PIN   GPIO_Pin_1
#define LED_V5F_PORT  GPIOA

#endif /* __HARDWARE_H__ */
