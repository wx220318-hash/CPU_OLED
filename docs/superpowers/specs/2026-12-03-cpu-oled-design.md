# CPU OLED 监视器设计

0.96 英寸 OLED 显示这台 Windows 电脑的 CPU 总占用率和 CPU 封装温度。读数同时来自一次有效采样，连续 3 秒收不到完整有效帧时清除两项数字。

## 方案

- 板载 CH340 转 USART1。已识别到 COM7，使用一根 USB 数据线和板上的转串口电路。采用此方案。
- STM32 原生 USB CDC。可以提供独立虚拟串口，需要编写并维护 USB 设备固件。

## 工程与接线

目标为照片所示 STM32F103ZET6-MINI。用独立 STM32CubeMX 生成 STM32CubeIDE 工程，目录为 `D:\STM32Workspace\CPU_OLED`。使用板载 HSE，X2 照片读数为 8 MHz，配置 PLL ×9。USART1 用 PA9/PA10，115200 8N1。OLED 以 3.3 V 供电，用 I²C1 PB6 SCL 和 PB7 SDA。固件按 128×64 SSD1306 初始化，依次探测 7 位地址 0x3C、0x3D。SWD 使用 PA13/PA14。

## 数据与显示

Windows 每秒用系统 CPU 时间计算总占用率，用 LibreHardwareMonitor 读 Intel CPU 的 `CPU Package`。占用率和温度都有效才发一帧整数。采样失败时等待下一次采样。

串口帧为 `@CPU,037,056*HH\n`。三位整数分别表示占用率 0–100% 和温度 0–125°C。校验是对 `CPU,037,056` 计算的 CRC-8，初值 0、多项式 0x07、无反射及末异或，使用两位大写十六进制。STM32 在完整帧通过语法、范围与校验检查时记录毫秒时刻。

上电先显示 `WAIT`。从上电或最后一帧有效数据起满 3000 毫秒时显示 `NO DATA`，并清掉两项读数。收到有效帧就恢复显示。固件以毫秒计数器驱动状态。OLED 驱动、串口接收和显示逻辑使用独立 C 模块。OLED 驱动保存在 D:\STM32Workspace\Hardware\SSD1306，项目模块保存在 D:\STM32Workspace\Hardware\CPU_OLED，由 CubeIDE 链接使用。

## 验收

CubeIDE 清洁编译成功。测试上电后 2999/3000 毫秒、有效帧续期、损坏帧后的恢复、计数器回绕以及主机无法采样的情形。用实体板分别看上电等待、传输读数、停发超时和恢复传输。
