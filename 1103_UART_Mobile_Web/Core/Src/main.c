/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    main.c
  * @brief   Spark_DHT11_Web: local clock + DHT11 + USART1 ENV/ERR/TIME/ACK
  *          STM32F407ZET6, ILI9341 320x240, 6-digit 7-seg, DHT11 PC13
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"
#include "gpio.h"
#include "fsmc.h"
#include "dht11.h"
#include <stdio.h>
#include <string.h>

#define LCD_CMD   (*(volatile uint16_t *)0x6C00007EUL)
#define LCD_DATA  (*(volatile uint16_t *)0x6C000080UL)
#define SEG_ADDR  (*(volatile uint16_t *)0x68000000UL)

#define LCD_W 320
#define LCD_H 240
#define WHITE 0xFFFF
#define BLUE  0x001F
#define GREEN 0x07E0
#define RED   0xF800

UART_HandleTypeDef huart1;
TIM_HandleTypeDef htim6;
TIM_HandleTypeDef htim7;

typedef struct {
    uint16_t year;
    uint8_t month, day, week;
    uint8_t hour, minute, second;
} DateTime;

static volatile DateTime dt = {2026, 11, 29, 7, 12, 0, 0};

static volatile uint8_t rx_byte;
static char rx_line[96];
static volatile uint8_t rx_len = 0;
static char cmd_line[96];
static volatile uint8_t cmd_ready = 0;

static uint32_t last_success_tick = 0;
static uint8_t last_dht_status = 0;
static uint8_t dht_ever_valid = 0;

static uint32_t last_env = 0;
static uint32_t last_display = 0;
static uint32_t last_key = 0;

void SystemClock_Config(void);

/* ------------------------------- 5x7 字库 ------------------------------- */
static const uint8_t g0[7]  = {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E};
static const uint8_t g1[7]  = {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E};
static const uint8_t g2[7]  = {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F};
static const uint8_t g3[7]  = {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E};
static const uint8_t g4[7]  = {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02};
static const uint8_t g5[7]  = {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E};
static const uint8_t g6[7]  = {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E};
static const uint8_t g7[7]  = {0x1F,0x01,0x02,0x04,0x08,0x08,0x08};
static const uint8_t g8[7]  = {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E};
static const uint8_t g9[7]  = {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C};
static const uint8_t gA[7]  = {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11};
static const uint8_t gC[7]  = {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E};
static const uint8_t gD[7]  = {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E};
static const uint8_t gE[7]  = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F};
static const uint8_t gH[7]  = {0x11,0x11,0x11,0x1F,0x11,0x11,0x11};
static const uint8_t gI[7]  = {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E};
static const uint8_t gK[7]  = {0x11,0x12,0x14,0x18,0x14,0x12,0x11};
static const uint8_t gL[7]  = {0x10,0x10,0x10,0x10,0x10,0x10,0x1F};
static const uint8_t gM[7]  = {0x11,0x1B,0x15,0x15,0x11,0x11,0x11};
static const uint8_t gO[7]  = {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E};
static const uint8_t gP[7]  = {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
static const uint8_t gR[7]  = {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11};
static const uint8_t gS[7]  = {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E};
static const uint8_t gT[7]  = {0x1F,0x04,0x04,0x04,0x04,0x04,0x04};
static const uint8_t gU[7]  = {0x11,0x11,0x11,0x11,0x11,0x11,0x0E};
static const uint8_t gW[7]  = {0x11,0x11,0x11,0x15,0x15,0x1B,0x11};
static const uint8_t gCol[7]= {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00};
static const uint8_t gDash[7]={0x00,0x00,0x00,0x1F,0x00,0x00,0x00};
static const uint8_t gDot[7] = {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C};
static const uint8_t gPct[7] = {0x18,0x19,0x02,0x04,0x08,0x13,0x03};
static const uint8_t gSp[7]  = {0x00,0x00,0x00,0x00,0x00,0x00,0x00};

static const uint8_t *glyph(char c)
{
    switch (c) {
        case '0': return g0; case '1': return g1; case '2': return g2;
        case '3': return g3; case '4': return g4; case '5': return g5;
        case '6': return g6; case '7': return g7; case '8': return g8;
        case '9': return g9; case 'A': return gA; case 'C': return gC;
        case 'D': return gD; case 'E': return gE; case 'H': return gH;
        case 'I': return gI; case 'K': return gK; case 'L': return gL;
        case 'M': return gM; case 'O': return gO; case 'P': return gP;
        case 'R': return gR; case 'S': return gS; case 'T': return gT;
        case 'U': return gU; case 'W': return gW;
        case ':': return gCol; case '-': return gDash; case '.': return gDot;
        case '%': return gPct; default: return gSp;
    }
}

/* ------------------------------- LCD ------------------------------- */
static void LCD_WR_REG(uint16_t cmd)  { LCD_CMD = cmd; }
static void LCD_WR_DATA(uint16_t data){ LCD_DATA = data; }

static void LCD_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    LCD_WR_REG(0x2A);
    LCD_WR_DATA(x0 >> 8); LCD_WR_DATA(x0 & 0xFF);
    LCD_WR_DATA(x1 >> 8); LCD_WR_DATA(x1 & 0xFF);
    LCD_WR_REG(0x2B);
    LCD_WR_DATA(y0 >> 8); LCD_WR_DATA(y0 & 0xFF);
    LCD_WR_DATA(y1 >> 8); LCD_WR_DATA(y1 & 0xFF);
    LCD_WR_REG(0x2C);
}

static void LCD_Fill(uint16_t color)
{
    uint32_t i;
    LCD_SetWindow(0, 0, LCD_W - 1, LCD_H - 1);
    for (i = 0; i < (uint32_t)LCD_W * LCD_H; i++) LCD_WR_DATA(color);
}

static void LCD_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    uint32_t i;
    if (x >= LCD_W || y >= LCD_H) return;
    if (x + w > LCD_W) w = LCD_W - x;
    if (y + h > LCD_H) h = LCD_H - y;
    LCD_SetWindow(x, y, x + w - 1, y + h - 1);
    for (i = 0; i < (uint32_t)w * h; i++) LCD_WR_DATA(color);
}

static void LCD_DrawChar(uint16_t x, uint16_t y, char c, uint8_t scale,
                         uint16_t fg, uint16_t bg)
{
    const uint8_t *rows = glyph(c);
    uint8_t i, j;
    LCD_FillRect(x, y, 5 * scale, 7 * scale, bg);
    for (i = 0; i < 7; i++)
        for (j = 0; j < 5; j++)
            if (rows[i] & (1 << (4 - j)))
                LCD_FillRect(x + j * scale, y + i * scale, scale, scale, fg);
}

static void LCD_DrawString(uint16_t x, uint16_t y, const char *s, uint8_t scale,
                           uint16_t fg, uint16_t bg)
{
    while (*s) {
        LCD_DrawChar(x, y, *s, scale, fg, bg);
        x += 6 * scale;
        s++;
    }
}

static void LCD_Init(void)
{
    HAL_Delay(150);
    LCD_WR_REG(0xCF); LCD_WR_DATA(0x00); LCD_WR_DATA(0xC1); LCD_WR_DATA(0x30);
    LCD_WR_REG(0xED); LCD_WR_DATA(0x64); LCD_WR_DATA(0x03); LCD_WR_DATA(0x12); LCD_WR_DATA(0x81);
    LCD_WR_REG(0xE8); LCD_WR_DATA(0x85); LCD_WR_DATA(0x10); LCD_WR_DATA(0x7A);
    LCD_WR_REG(0xCB); LCD_WR_DATA(0x39); LCD_WR_DATA(0x2C); LCD_WR_DATA(0x00); LCD_WR_DATA(0x34); LCD_WR_DATA(0x02);
    LCD_WR_REG(0xF7); LCD_WR_DATA(0x20);
    LCD_WR_REG(0xEA); LCD_WR_DATA(0x00); LCD_WR_DATA(0x00);
    LCD_WR_REG(0xC0); LCD_WR_DATA(0x1B);
    LCD_WR_REG(0xC1); LCD_WR_DATA(0x01);
    LCD_WR_REG(0xC5); LCD_WR_DATA(0x30); LCD_WR_DATA(0x30);
    LCD_WR_REG(0xC7); LCD_WR_DATA(0xB7);
    LCD_WR_REG(0x36); LCD_WR_DATA(0x68);
    LCD_WR_REG(0x3A); LCD_WR_DATA(0x55);
    LCD_WR_REG(0xB1); LCD_WR_DATA(0x00); LCD_WR_DATA(0x1A);
    LCD_WR_REG(0xB6); LCD_WR_DATA(0x0A); LCD_WR_DATA(0xA2);
    LCD_WR_REG(0xF2); LCD_WR_DATA(0x00);
    LCD_WR_REG(0x26); LCD_WR_DATA(0x01);
    LCD_WR_REG(0xE0);
    LCD_WR_DATA(0x0F); LCD_WR_DATA(0x2A); LCD_WR_DATA(0x28); LCD_WR_DATA(0x0E);
    LCD_WR_DATA(0x08); LCD_WR_DATA(0x54); LCD_WR_DATA(0x49); LCD_WR_DATA(0x43);
    LCD_WR_DATA(0x0A); LCD_WR_DATA(0x0F); LCD_WR_DATA(0x00); LCD_WR_DATA(0x00);
    LCD_WR_DATA(0x00); LCD_WR_DATA(0x00); LCD_WR_DATA(0x00);
    LCD_WR_REG(0xE1);
    LCD_WR_DATA(0x00); LCD_WR_DATA(0x15); LCD_WR_DATA(0x17); LCD_WR_DATA(0x07);
    LCD_WR_DATA(0x11); LCD_WR_DATA(0x06); LCD_WR_DATA(0x28); LCD_WR_DATA(0x56);
    LCD_WR_DATA(0x3C); LCD_WR_DATA(0x05); LCD_WR_DATA(0x10); LCD_WR_DATA(0x3F);
    LCD_WR_DATA(0x3F);
    HAL_Delay(120);
    LCD_WR_REG(0x11);
    HAL_Delay(120);
    LCD_WR_REG(0x29);
    LCD_Fill(WHITE);
}

/* ------------------------------- 日期时间 ------------------------------- */
static uint8_t is_leap(uint16_t y)
{
    return ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 1 : 0;
}

static uint8_t days_in_month(uint16_t y, uint8_t m)
{
    static const uint8_t d[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (m == 2 && is_leap(y)) return 29;
    if (m < 1 || m > 12) return 31;
    return d[m - 1];
}

static uint8_t weekday_of(uint16_t y, uint8_t m, uint8_t d)
{
    static const uint8_t t[12] = {0,3,2,5,0,3,5,1,4,6,2,4};
    uint8_t w;
    if (m < 3) y -= 1;
    w = (uint8_t)((y + y/4 - y/100 + y/400 + t[m-1] + d) % 7);
    return (w == 0) ? 7 : w;
}

static void date_add_minute(void)
{
    dt.minute++;
    if (dt.minute < 60) return;
    dt.minute = 0;
    dt.hour++;
    if (dt.hour < 24) return;
    dt.hour = 0;
    dt.day++;
    dt.week = (dt.week % 7) + 1;
    if (dt.day <= days_in_month(dt.year, dt.month)) return;
    dt.day = 1;
    dt.month++;
    if (dt.month <= 12) return;
    dt.month = 1;
    dt.year++;
}

static void date_add_second(void)
{
    dt.second++;
    if (dt.second >= 60) {
        dt.second = 0;
        date_add_minute();
    }
}

/* ------------------------------- 7 段 ------------------------------- */
static const uint8_t seg_code[10] = {0xC0,0xF9,0xA4,0xB0,0x99,0x92,0x82,0xF8,0x80,0x90};
static const uint8_t seg_sel[6]   = {0xFE,0xFD,0xFB,0xF7,0xEF,0xDF};
static uint8_t seg_idx = 0;

/* TIM7 1 kHz 中断里每次只扫一位：6 位循环约 166 Hz，稳定且亮 */
static void seg_scan(void)
{
    uint8_t code;
    uint8_t vals[6];

    vals[0] = dt.hour / 10;
    vals[1] = dt.hour % 10;
    vals[2] = dt.minute / 10;
    vals[3] = dt.minute % 10;
    vals[4] = dt.second / 10;
    vals[5] = dt.second % 10;

    code = seg_code[vals[seg_idx]];
    if (seg_idx == 1) code &= 0x7F;   /* 共阳极：HH.MM 的小数点 */
    SEG_ADDR = ((uint16_t)seg_sel[seg_idx] << 8) | code;
    seg_idx++;
    if (seg_idx >= 6) seg_idx = 0;
}

/* ------------------------------- USART1 ------------------------------- */
static void uart_send(const char *s)
{
    HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 100);
}

static const char *sensor_state_text(void)
{
    uint32_t now = HAL_GetTick();
    if (dht_ever_valid && (uint32_t)(now - last_success_tick) <= 7000) return "OK";
    if (dht_ever_valid) return "STALE";
    return "ERR";
}

static void send_env(void)
{
    char buf[128];
    const char *st = sensor_state_text();
    if (dht_ever_valid) {
        snprintf(buf, sizeof(buf),
                 "ENV,%04u-%02u-%02u,%02u:%02u:%02u,%u.%u,%u.%u,%s\r\n",
                 dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second,
                 dht11.raw[2], dht11.raw[3], dht11.raw[0], dht11.raw[1], st);
    } else {
        snprintf(buf, sizeof(buf),
                 "ENV,%04u-%02u-%02u,%02u:%02u:%02u,--,--,%s\r\n",
                 dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second, st);
    }
    uart_send(buf);
}

static int parse_time_cmd(const char *s, DateTime *out)
{
    int y, mo, d, h, mi, sec;
    int n = sscanf(s, "TIME,%d-%d-%d,%d:%d:%d", &y, &mo, &d, &h, &mi, &sec);
    if (n != 6)
        n = sscanf(s, "TIME %d-%d-%d %d:%d:%d", &y, &mo, &d, &h, &mi, &sec);
    if (n != 6) return 0;
    if (y < 2000 || y > 2099 || mo < 1 || mo > 12) return 0;
    if (d < 1 || d > days_in_month((uint16_t)y, (uint8_t)mo)) return 0;
    if (h < 0 || h > 23 || mi < 0 || mi > 59 || sec < 0 || sec > 59) return 0;
    out->year = (uint16_t)y;
    out->month = (uint8_t)mo;
    out->day = (uint8_t)d;
    out->week = weekday_of((uint16_t)y, (uint8_t)mo, (uint8_t)d);
    out->hour = (uint8_t)h;
    out->minute = (uint8_t)mi;
    out->second = (uint8_t)sec;
    return 1;
}

static void process_command(void)
{
    char *p = cmd_line;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '\0') return;

    if (strncmp(p, "TIME", 4) == 0) {
        DateTime t;
        if (parse_time_cmd(p, &t)) {
            dt = t;
            uart_send("ACK,TIME,OK\r\n");
        } else {
            uart_send("ACK,TIME,ERR\r\n");
            uart_send("ERR,TIME,INVALID\r\n");
        }
    } else {
        uart_send("ERR,CMD,UNKNOWN\r\n");
    }
    cmd_ready = 0;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1) {
        if (rx_byte == 0xFF) {
            rx_len = 0;              /* 上位机 0xFF 探测，恢复行边界 */
        } else if (rx_byte == '\n' || rx_byte == '\r') {
            if (rx_len > 0 && !cmd_ready) {
                memcpy(cmd_line, rx_line, rx_len);
                cmd_line[rx_len] = '\0';
                cmd_ready = 1;
            }
            rx_len = 0;
        } else if (rx_len < sizeof(rx_line) - 1) {
            rx_line[rx_len++] = (char)rx_byte;
        }
        HAL_UART_Receive_IT(&huart1, (uint8_t *)&rx_byte, 1);
    }
}

/* ------------------------------- 显示 ------------------------------- */
static void display_update(void)
{
    char line[40];
    const char *st;

    LCD_FillRect(0, 8, 320, 20, WHITE);
    snprintf(line, sizeof(line), "DATE %04u-%02u-%02u", dt.year, dt.month, dt.day);
    LCD_DrawString(8, 8, line, 2, BLUE, WHITE);

    LCD_FillRect(0, 45, 320, 40, BLUE);
    snprintf(line, sizeof(line), "%02u:%02u:%02u", dt.hour, dt.minute, dt.second);
    LCD_DrawString(64, 49, line, 4, RED, BLUE);

    LCD_FillRect(0, 110, 320, 70, BLUE);
    if (dht_ever_valid) snprintf(line, sizeof(line), "TEMP %u.%u C", dht11.raw[2], dht11.raw[3]);
    else snprintf(line, sizeof(line), "TEMP --.- C");
    LCD_DrawString(8, 118, line, 3, WHITE, BLUE);

    if (dht_ever_valid) snprintf(line, sizeof(line), "HUMI %u.%u %%", dht11.raw[0], dht11.raw[1]);
    else snprintf(line, sizeof(line), "HUMI --.- %%");
    LCD_DrawString(8, 150, line, 3, WHITE, BLUE);

    LCD_FillRect(0, 200, 320, 35, WHITE);
    st = sensor_state_text();
    snprintf(line, sizeof(line), "DHT11 %s", st);
    LCD_DrawString(8, 205, line, 2, (st[0] == 'O') ? GREEN : RED, WHITE);
}

/* ------------------------------- 按键 ------------------------------- */
static void key_scan(void)
{
    uint32_t now = HAL_GetTick();
    if (now - last_key < 200) return;
    if (HAL_GPIO_ReadPin(GPIOE, GPIO_PIN_0) == GPIO_PIN_RESET) {
        dt.hour = (dt.hour + 1) % 24; last_key = now;
    } else if (HAL_GPIO_ReadPin(GPIOE, GPIO_PIN_1) == GPIO_PIN_RESET) {
        dt.minute = (dt.minute + 1) % 60; last_key = now;
    } else if (HAL_GPIO_ReadPin(GPIOE, GPIO_PIN_2) == GPIO_PIN_RESET) {
        dt.second = (dt.second + 1) % 60; last_key = now;
    }
}

/* ------------------------------- 外设初始化 ------------------------------- */
static void GPIO_Extra_Init(void)
{
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOE_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOE, &gpio);
}

void MX_USART1_UART_Init(void)
{
    huart1.Instance = USART1;
    huart1.Init.BaudRate = 115200;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits = UART_STOPBITS_1;
    huart1.Init.Parity = UART_PARITY_NONE;
    huart1.Init.Mode = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart1) != HAL_OK) Error_Handler();
}

void HAL_UART_MspInit(UART_HandleTypeDef *uartHandle)
{
    GPIO_InitTypeDef gpio = {0};
    if (uartHandle->Instance == USART1) {
        __HAL_RCC_USART1_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();
        gpio.Pin = GPIO_PIN_9 | GPIO_PIN_10;
        gpio.Mode = GPIO_MODE_AF_PP;
        gpio.Pull = GPIO_PULLUP;
        gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
        gpio.Alternate = GPIO_AF7_USART1;
        HAL_GPIO_Init(GPIOA, &gpio);
        HAL_NVIC_SetPriority(USART1_IRQn, 1, 0);
        HAL_NVIC_EnableIRQ(USART1_IRQn);
    }
}

void MX_TIM6_Init(void)
{
    TIM_ClockConfigTypeDef clk = {0};
    TIM_MasterConfigTypeDef master = {0};
    htim6.Instance = TIM6;
    htim6.Init.Prescaler = 8399;
    htim6.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim6.Init.Period = 9999;
    htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&htim6) != HAL_OK) Error_Handler();
    clk.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    if (HAL_TIM_ConfigClockSource(&htim6, &clk) != HAL_OK) Error_Handler();
    master.MasterOutputTrigger = TIM_TRGO_RESET;
    master.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim6, &master) != HAL_OK) Error_Handler();
    HAL_TIM_Base_Start_IT(&htim6);
}

void MX_TIM7_Init(void)
{
    TIM_ClockConfigTypeDef clk = {0};
    TIM_MasterConfigTypeDef master = {0};
    htim7.Instance = TIM7;
    htim7.Init.Prescaler = 83;
    htim7.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim7.Init.Period = 999;
    htim7.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&htim7) != HAL_OK) Error_Handler();
    clk.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    if (HAL_TIM_ConfigClockSource(&htim7, &clk) != HAL_OK) Error_Handler();
    master.MasterOutputTrigger = TIM_TRGO_RESET;
    master.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim7, &master) != HAL_OK) Error_Handler();
    HAL_TIM_Base_Start_IT(&htim7);
}

void HAL_TIM_Base_MspInit(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM6) {
        __HAL_RCC_TIM6_CLK_ENABLE();
        HAL_NVIC_SetPriority(TIM6_DAC_IRQn, 2, 0);
        HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);
    } else if (htim->Instance == TIM7) {
        __HAL_RCC_TIM7_CLK_ENABLE();
        HAL_NVIC_SetPriority(TIM7_IRQn, 2, 0);
        HAL_NVIC_EnableIRQ(TIM7_IRQn);
    }
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM6) date_add_second();
    else if (htim->Instance == TIM7) seg_scan();
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == GPIO_PIN_13) DHT11_EdgeIRQ();
}

/* ------------------------------- main ------------------------------- */
int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_FSMC_Init();
    GPIO_Extra_Init();

    DHT11_Init();
    LCD_Init();
    MX_USART1_UART_Init();
    MX_TIM6_Init();
    MX_TIM7_Init();
    HAL_UART_Receive_IT(&huart1, (uint8_t *)&rx_byte, 1);

    display_update();

    while (1) {
        DHT11_Task();

        if (dht11.status == 0 && dht11.valid) {
            last_success_tick = HAL_GetTick();
            dht_ever_valid = 1;
        }
        if (dht11.status != last_dht_status) {
            if (dht11.status != 0) {
                char e[32];
                snprintf(e, sizeof(e), "ERR,DHT11,%u\r\n", dht11.status);
                uart_send(e);
            }
            last_dht_status = dht11.status;
        }

        if (cmd_ready) process_command();
        key_scan();

        /* TIM7 中断已经负责逐位扫描，这里不再重复写 */

        if ((uint32_t)(HAL_GetTick() - last_env) >= 1000) {
            last_env = HAL_GetTick();
            send_env();
        }
        if ((uint32_t)(HAL_GetTick() - last_display) >= 200) {
            last_display = HAL_GetTick();
            display_update();
        }
    }
}

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState = RCC_HSE_ON;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLM = 4;
    osc.PLL.PLLN = 168;
    osc.PLL.PLLP = RCC_PLLP_DIV2;
    osc.PLL.PLLQ = 4;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) Error_Handler();
    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                  | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV4;
    clk.APB2CLKDivider = RCC_HCLK_DIV2;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_5) != HAL_OK) Error_Handler();
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) { }
}
