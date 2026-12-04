# CPU OLED 监视器 v1.1.0

工程位于 `D:\STM32Workspace\CPU_OLED`。Windows 每秒采集 CPU 总占用率、GPU 核心占用率、GPU 核心温度和 `CPU Package` 封装温度。OLED 上行显示 CPU，下行显示 GPU，数值单位为百分比和摄氏度。

上电显示 `WAIT`。CPU 和 GPU 各自按最后一帧有效数据计时。一路连续 3 秒没有有效帧时，该行两个数值显示 `--`，另一路仍可实时更新。两路都过期时显示 `NO DATA`。任一路收到有效帧后自动恢复。

## 接线

断电后按 OLED 正面的丝印接线。开发板为照片中的 STM32F103ZET6-MINI。

| OLED | 开发板 |
|---|---|
| GND | GND |
| VCC | 3V3 |
| SCL | PB6 |
| SDA | PB7 |

PB6 和 PB7 位于照片中靠近 WKUP、RST 的右侧排针。固件使用 I²C1、100 kHz，按 128×64 SSD1306 初始化，依次探测 7 位 I²C 地址 0x3C 和 0x3D。屏幕控制器型号以实物为准。OLED 供电和 I²C 上拉都使用 3.3 V。

电脑通过开发板板载 USB 转串口连接 USART1。照片中的 CH340C 转串口芯片紧邻标作 USB2 的接口。插好数据线后，在设备管理器确认出现的 `USB-SERIAL CH340` 端口。本电脑当前为 `COM7`。应用串口参数为 115200、8N1、无流控。

## 在 CubeMX 和 CubeIDE 中打开

- 用 STM32CubeMX 打开 `CPU_OLED.ioc`。配置为 STM32F103ZET6、HSE 8 MHz、PLL ×9 得到 72 MHz，使用 PA9/PA10 的 USART1 和 PA13/PA14 的 SWD。
- 启动 STM32CubeIDE 并选择 `D:\STM32Workspace`。项目已导入该工作区。若切换了工作区，使用 **现有项目导入工作区**，选 `D:\STM32Workspace\CPU_OLED`。
- 执行 **Build Project**，生成 `Debug\CPU_OLED.elf`。首次交付也附有同次 ELF 转换的 `Debug\CPU_OLED.hex`。改动并重新编译后用新 ELF 下载，或从新 ELF 重新导出 HEX。
- `main.c` 负责初始化、主循环和 HAL 串口回调转发。安装在本机工作区时，CubeIDE 的 `Hardware` 使用目录联接，从 `D:\STM32Workspace\Hardware` 编译共享模块。Git 记录模块源码，检出仓库后 `Hardware` 是普通源码目录，可以直接导入 CubeIDE 编译。
- `Hardware\CPU_OLED` 包含协议解析、超时状态、USART 接收、画面和应用协调。`Hardware\SSD1306` 包含 OLED 驱动和帧缓冲定义，其他 STM32CubeIDE 工程可以单独链接此模块并配置自身的 I²C 外设。

## 下载到开发板

有 ST-LINK 时，用 CubeIDE 的 **Debug As → STM32 C/C++ Application**，调试器选 ST-LINK、接口用 SWD。SWDIO 和 SWCLK 接 PA13、PA14，GND 共地，探头带 VTref 时接板端 3V3，开发板从 USB 供电。调试停在 main 时，按 F8 继续运行。

通过板载 CH340 下载时，关闭占用 COM7 的窗口。将 BOOT0 置 1、BOOT1 置 0，按 RST。用 STM32CubeProgrammer 选 **UART → COM7 → 115200 → Even parity**，连接后下载 `Debug\CPU_OLED.hex` 并校验。下载后把 BOOT0 恢复为 0，再按 RST。[ST 系统引导说明](https://www.st.com/resource/en/application_note/an2606-introduction-to-system-memory-boot-mode-stmicroelectronics.pdf#page=120)

## 发送实时数据

右键 `pc\CpuOledSender.exe`，选 **以管理员身份运行**。该程序默认发到 `COM7`。如果端口变了，从管理员终端运行，例如

```powershell
& 'D:\STM32Workspace\CPU_OLED\pc\CpuOledSender.exe' COM9
```

`Ctrl+C` 停止发送。传入 `--probe` 可读取三组样本并打印串口帧，期间不开串口。CPU 使用 Windows 系统计时和 LibreHardwareMonitor 0.9.6。管理员权限和已安装的 PawnIO 用于读取 CPU 封装温度。GPU 读取 NVIDIA 驱动在 System32 提供的 NVML，选第 0 块 NVIDIA 显卡，这台电脑上是 RTX 4060 Laptop GPU。读取不到有效 GPU 数据时，GPU 行显示占位符。[Microsoft CPU 时间接口](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getsystemtimes) · [LibreHardwareMonitor 发行版](https://github.com/LibreHardwareMonitor/LibreHardwareMonitor/releases/tag/v0.9.6) · [NVIDIA NVML](https://docs.nvidia.com/deploy/nvml-api/latest/nvml-api-reference.html)

新版上位机和初版固件组合时仍可显示 CPU。刷入同版本的新版固件后即可显示 GPU 行。

## 实物验收

1. 关闭发送端，按板上 RST，确认屏幕从 `WAIT` 切到 `NO DATA`。
2. 启动发送端，确认 CPU 和 GPU 两行都显示占用率和温度。
3. 保持开发板通电，按 `Ctrl+C` 停止发送。观察最近一帧起约 3 秒后，屏幕清掉四项数字并显示 `NO DATA`。
4. 再次运行发送端，确认读数自动恢复。

桌面测试覆盖帧校验、超时边界、超时前到帧、定时计数回绕、OLED 缓冲区清除及 Windows 采样异常后恢复。实物下载和屏显需要按上面的流程确认。
