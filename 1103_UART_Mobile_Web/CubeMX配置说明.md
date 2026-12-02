# CubeMX 配置说明

当前 `Spark_DHT11_Web.ioc` 来自 LCD/数码管底板，保留了 FSMC、RCC 和基础 GPIO。USART1、TIM6、TIM7、PC13、PE0~PE2 的应用初始化写在 `Core/Src/main.c`，所以**不要直接点 CubeMX 的 Generate Code**；需要先生成前补全下列配置，或直接使用当前可编译工程。

## 时钟

- HSE：8 MHz；
- SYSCLK：168 MHz；
- APB1 定时器时钟：84 MHz；
- APB2：84 MHz；
- TIM6：Prescaler 8399，Period 9999 → 1 Hz；
- TIM7：Prescaler 83，Period 999 → 1 kHz（数码管扫描）。

## 引脚

| 功能 | 引脚 | 配置 |
|---|---|---|
| USART1 TX | PA9 | AF7，115200-8-N-1 |
| USART1 RX | PA10 | AF7，上拉 |
| DHT11 DATA | PC13 | 开漏/EXTI，4.7 kΩ 上拉到 3.3 V |
| 按键 时/分/秒 | PE0/PE1/PE2 | GPIO_Input，Pull-up |
| LCD | FSMC NE4 / A6 / D0~D15 | 16 位并口 |
| 数码管 | FSMC NE3 | 16 位，地址 0x68000000 |
| SWD | PA13/PA14 | Serial Wire |

## 外设

- **USART1**：Asynchronous，115200，8 位，1 停止位，无校验，无流控；NVIC 使能 USART1。
- **TIM6**：内部时钟，1 Hz，更新中断；NVIC TIM6_DAC。
- **TIM7**：内部时钟，1 kHz，更新中断；NVIC TIM7。
- **EXTI13**：PC13，上升/下降沿，NVIC EXTI15_10；DHT11 驱动会在采集时切换 PC13 方向。
- **FSMC**：Bank3（NE3）和 Bank4（NE4），16 位 SRAM 模式，LCD 用 A6 区分命令/数据。

## 生成后必须保留

- `Core/Src/main.c` 中的 `USER CODE` 区；
- `Core/Src/dht11.c`、`Core/Inc/dht11.h`；
- `cmsis-dap.cfg`；
- `pc/` 和 `tools/`。

当前工程已经用上述配置编译通过，HEX 位于 `firmware/Spark_DHT11_Web.hex`。
