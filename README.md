# Coding Day / NUCLEO-F446RE 接线与实现说明

目标工程：STM32CubeIDE / STM32F446RET6。Coding Day 应用使用 TIM4_CH1/PB6 与 TIM4_CH2/PB7 控制单路 MC520，PB1/PB15 外部中断选择正反转，ADC1_IN0（PA0）读取电位器；TIM3_CH2（PA7）输入捕获编码器 A 相边沿，TIM1 和 TIM8 以硬件正交模式读取左右编码器。K3（PB14）切换 OLED 上的四位成员展示页（MEMBER 1/2/3/5）。OLED SSD1306 初始化设置为上下翻转。

## Coding Day 接线

| 功能 | NUCLEO-F446RE 引脚 | 连接 |
| --- | --- | --- |
| 编码器左 A | PA8/TIM1_CH1 | Arduino D7，CN9 pin 8 |
| 编码器左 B | PA9/TIM1_CH2 | Arduino D8，CN5 pin 1 |
| 编码器右 A | PC6/TIM8_CH1 | CN10 pin 3 |
| 编码器右 B | PC7/TIM8_CH2 | Arduino D9，CN9 pin 2 |
| 输入捕获 | PA7/TIM3_CH2 | Arduino D11，CN5 pin 4；接左编码器 A 相同一信号 |
| PWM | PB6/TIM4_CH1 | AT8236 电机输入 IN1 |
| 反向 PWM | PB7/TIM4_CH2 | AT8236 电机输入 IN2 |
| 电位器 | PA0/ADC1_IN0 | 电位器滑动端，端点接 3V3/GND |
| 正转按键 K1 | PB1/EXTI1 | 按下接 GND |
| 反转按键 K2 | PB15/EXTI15 | 按下接 GND |
| OLED 下一位 K3 | PB14/EXTI15_10 | 按下接 GND |

编码器逻辑电源与 NUCLEO 3V3 兼容，编码器 GND、NUCLEO GND、AT8236 GND 必须共地。不得向 STM32 输入 5 V。MC520 的 A 相和 B 相分别接到各自硬件正交通道；左 A 相再接到 PA7 供 TIM3 输入捕获。电机输出默认关闭，按方向键后按电位器占空比运行。TIM1/TIM8 使用 x4 正交计数，因此每输出轴转计数为 11 × 30 × 4 = 1320。

在 STM32CubeIDE 的 Debug Configurations 中启用 SWV/Serial Wire Viewer，Core Clock 设为 16 MHz，并在 SWV ITM Data Console 启用 Stimulus Port 0。固件约每 200 ms 输出一行编码器计数、输入捕获周期、频率、占空比、轴速 RPM、最低可测 RPM、ADC 原始值和 PWM 比较值。TIM3 的 16 位计数器由软件扩展为 32 位微秒时间戳，最低可测速度以整数 RPM 向上取整显示为 1 RPM。OLED 四页分别展示四位成员的主题和实时读数。

## 展示任务（Marking Criteria 对齐）

评分标准原列 6 个主题；本次 **Member 4（Timer Input Capture）与 Member 6（Encoder computations）已被划掉**，只需覆盖 **Member 1/2/3/5**。6 人分 4 题：**2 题单讲 + 2 题双讲**。

- 单讲：Member 1（最难，队长）、Member 5（难度适中）；
- 双讲：Member 3（配置与计算 / 运行与验证）、Member 2（中断配置 / 消抖与应用）。

| 成员 | 评分标准主题 | 形式 | 负责部分 | OLED 页 |
| --- | --- | --- | --- | --- |
| 你 | Member 1: Complete application functionality and data display/visualisation | 单讲 | 全部 | APP LEAD |
| 同学 A | Member 5: ADC operation and interrupt handling | 单讲 | 全部 | ADC SAMPLE |
| 同学 B | Member 3: Timer PWM configuration, generation and operation | 双讲 | 配置与计算 | PWM TIMER |
| 同学 C | Member 3: Timer PWM configuration, generation and operation | 双讲 | 运行与验证 | PWM TIMER |
| 同学 D | Member 2: Push-button handling and interrupts | 双讲 | 中断配置 | BUTTON INT |
| 同学 E | Member 2: Push-button handling and interrupts | 双讲 | 消抖/应用/演示 | BUTTON INT |

K3（PB14）循环四页，K4（PB13）当前未启用。输入捕获与编码器功能仍保留在固件中并继续运行，只作为 SWV 额外遥测，不参与评分。

上台步骤见 [任务分工.md](任务分工.md)（Word 版：[上台步骤.docx](上台步骤.docx)）：谁做哪题、上台前准备、每人一步步做什么。

