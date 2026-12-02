#ifndef __APP_H
#define __APP_H
#include "main.h"

/* 灯效模式 */
#define MODE_CONST      0   // 常亮
#define MODE_BLINK      1   // 闪烁
#define MODE_BREATH     2   // 呼吸
#define MODE_MAX        3

/* 时间参数（单位 ms，基于 TIM6 的 1ms 应用节拍） */
#define KEY_DEBOUNCE_MS    20    // 连续 20ms 低确认按下 / 连续 20ms 高确认释放
#define BLINK_INTERVAL_MS  500   // 每 500ms 翻转，完整周期约 1s
#define BREATH_UPDATE_2S   5     // 基础 2s 呼吸：每 5ms 更新一次 CCR1
#define BREATH_UPDATE_4S   10    // 4s 验证版：每 10ms 更新一次 CCR1
#define BREATH_STEP        4     // 每次步进 4

/* 呼吸速度选择：默认基础 2s；需要 4s 验证版时，注释掉上一行、放开下一行 */
#define BREATH_UPDATE_MS   BREATH_UPDATE_2S
// #define BREATH_UPDATE_MS   BREATH_UPDATE_4S

extern TIM_HandleTypeDef htim10;
void App_Run(void);
#endif
