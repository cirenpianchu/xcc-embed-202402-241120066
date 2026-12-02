#include "app.h"

/* ---- 灯效状态 ---- */
static uint8_t  led_mode    = MODE_CONST;   // 上电默认常亮
static uint16_t ccr_val     = 800;          // TIM10_CH1 比较值
static int16_t  breath_step = BREATH_STEP;  // 呼吸步进方向
static uint32_t app_ms      = 0;            // TIM6 1ms 应用节拍

/* ---- 按键消抖状态机（中断捕获、主循环轮询） ---- */
static volatile uint8_t key_edge   = 0;     // EXTI 回调里只记录候选边沿
static uint8_t  key_held   = 0;             // 1=已确认按下（按住不重复切换）
static uint16_t low_ticks  = 0;             // 连续低电平 ms 计数
static uint16_t high_ticks = 0;             // 连续高电平 ms 计数

/* ---- 灯效计时基准 ---- */
static uint32_t blink_tick  = 0;
static uint32_t breath_tick = 0;

/* TIM6 1ms 周期回调：只累加应用时间，不做灯效 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM6)
    {
        app_ms++;
    }
}

/* PE0 下降沿外部中断回调：只置候选事件标志，快速退出 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == GPIO_PIN_0)
    {
        key_edge = 1;
    }
}

/* 短临界区取走候选事件，避免读写交错丢失 */
static uint8_t take_key_edge(void)
{
    uint8_t e;
    __disable_irq();
    e = key_edge;
    key_edge = 0;
    __enable_irq();
    return e;
}

/* 按键服务：每 1ms 由主循环调用，读 PE0 电平做消抖 */
static void KeyService(void)
{
    GPIO_PinState level;
    (void)take_key_edge();   // 取走候选事件；电平判定以主循环采样为准

    level = HAL_GPIO_ReadPin(GPIOE, GPIO_PIN_0);   // 上拉：按下为低

    if (key_held == 0)
    {
        /* 未按下态：连续低电平确认按下 */
        if (level == GPIO_PIN_RESET)
        {
            if (low_ticks < 1000) low_ticks++;
            high_ticks = 0;
            if (low_ticks >= KEY_DEBOUNCE_MS)
            {
                key_held = 1;
                low_ticks = 0;
                /* 确认按下 -> 切换模式 */
                led_mode++;
                if (led_mode >= MODE_MAX) led_mode = 0;
                ccr_val = 0;
                breath_step = BREATH_STEP;
                blink_tick = app_ms;
                breath_tick = app_ms;
                if (led_mode == MODE_CONST) ccr_val = 800;
                htim10.Instance->CCR1 = ccr_val;
            }
        }
        else
        {
            low_ticks = 0;
        }
    }
    else
    {
        /* 已按下态：连续高电平确认释放，之后才允许下一次按下 */
        if (level == GPIO_PIN_SET)
        {
            if (high_ticks < 1000) high_ticks++;
            low_ticks = 0;
            if (high_ticks >= KEY_DEBOUNCE_MS)
            {
                key_held = 0;
                high_ticks = 0;
            }
        }
        else
        {
            high_ticks = 0;
        }
    }
}

/* 按当前模式更新时间条件与 CCR1，不阻塞 */
static void SetLightLevel(void)
{
    switch (led_mode)
    {
        case MODE_CONST:
            ccr_val = 800;
            htim10.Instance->CCR1 = ccr_val;
            break;
        case MODE_BLINK:
            if ((uint32_t)(app_ms - blink_tick) >= BLINK_INTERVAL_MS)
            {
                blink_tick = app_ms;
                ccr_val = (ccr_val == 800) ? 0 : 800;
                htim10.Instance->CCR1 = ccr_val;
            }
            break;
        case MODE_BREATH:
            if ((uint32_t)(app_ms - breath_tick) >= BREATH_UPDATE_MS)
            {
                breath_tick = app_ms;
                ccr_val += breath_step;
                if (ccr_val >= 800)
                {
                    ccr_val = 800;
                    breath_step = -BREATH_STEP;
                }
                else if (ccr_val <= 0)
                {
                    ccr_val = 0;
                    breath_step = BREATH_STEP;
                }
                htim10.Instance->CCR1 = ccr_val;
            }
            break;
        default:
            led_mode = MODE_CONST;
            break;
    }
}

/* 主循环入口：每次调用处理一次按键采样 + 灯效刷新，无阻塞 */
void App_Run(void)
{
    static uint32_t last_service_ms = 0;

    if ((uint32_t)(app_ms - last_service_ms) >= 1)
    {
        last_service_ms = app_ms;
        KeyService();
    }
    SetLightLevel();
}
