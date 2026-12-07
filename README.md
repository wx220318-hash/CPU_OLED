# CPU OLED v3.0.0 彩色 TFT 仪表盘

STM32F103ZET6-MINI 使用 2.8 寸、320×240 横屏。上方左侧的 CPU 和 GPU 卡片显示占用率和温度，右侧的 ROOM 卡片显示 DHT11 测得的室温和相对湿度（RH）。下方绘制最近 60 秒的 CPU 占用率，最新数据在右端。每秒保留最后一帧有效 CPU 数据，缺样的秒数留空。

CPU 和 GPU 各自接收数据。开机先显示 `WAIT`，某一路连续 3 秒没有有效数据就显示 `NO DATA`，收到有效帧后恢复。DHT11 约每 2.5 秒采样一次，读数错误会清除该卡片的旧数值。DHT11 和串口数据独立更新。

## 接线

断电后，把 ALIENTEK TFTLCD MODULE V2.3 插到 ZET6-MINI 顶部标有 `TFT` 的 2×17 插座。将模块标有 `CS / RS` 的一端对准开发板 TFT 插座的 `PG12 / PG0` 端（1、2 脚）。若插座没有标出 1 脚，可用万用表的通断档从侧排针的 `PG12`、`PG0` 找出对应的插孔。确认两排各 17 针对齐，保持模块原有的 3 V 背光焊桥设置。OLED 和旋转编码器可拆下。[正点原子 2.8 寸 TFT 模块资料](https://www.openedv.com/thread-3193-1-1.html)

| DHT11 丝印 | ZET6-MINI |
|---|---|
| `VCC` | `3V3` |
| `DATA` | `PB10` |
| `GND` | `GND` |

`PB10` 在左侧排针靠近 USB2 的 `PB11/PB10` 一对。DHT11 用短线连接。Windows 的数据线仍插开发板板载 CH340 的 `USB2`，在设备管理器查看 `USB-SERIAL CH340` 的实际 COM 号。[奥松 DHT11 产品手册](https://www.aosong.com/userfiles/files/media/DHT11%E6%B8%A9%E6%B9%BF%E5%BA%A6%E4%BC%A0%E6%84%9F%E5%99%A8%E8%AF%B4%E6%98%8E%E4%B9%A6%EF%BC%88%E4%B8%AD%EF%BC%89%20A0-1208.pdf#page=8)

## 在 CubeMX 和 CubeIDE 中打开

- 用 STM32CubeMX 打开 `CPU_OLED.ioc`。时钟使用 8 MHz HSE，PLL ×9 到 72 MHz。USART1 使用 PA9/PA10，PB10 捕捉 DHT11 下降沿。
- TFT 使用 FSMC Bank 4 的 16 位并口。`CS` 接 PG12/NE4、`RS` 接 PG0/A10、`WR` 接 PD5/NWE、`RD` 接 PD4/NOE、`BL` 接 PB0，复位随开发板 NRST。对应命令地址 `0x6C000000`，数据地址 `0x6C000800`。[STM32 RM0008，FSMC 章节](https://www.st.com/resource/en/reference_manual/rm0008-.pdf)
- 用 STM32CubeIDE 打开 `D:\STM32Workspace`。在其他工作区可用 **File → Import → Existing Projects into Workspace** 导入 `D:\STM32Workspace\CPU_OLED`。选择 **Build Configurations → Set Active → Release** 后执行 **Build Project**，生成 `Release\CPU_OLED.elf`。若要使用 Intel HEX，从本次 ELF 导出 `Release\CPU_OLED.hex`。
- `Hardware\TFT_LCD` 存放彩屏驱动，`Hardware\CPU_OLED` 存放串口、曲线和界面，`Hardware\DHT11` 存放温湿度驱动。本机工程的对应目录联接到 `D:\STM32Workspace\Hardware`。Git 中有完整的模块源码，检出后可直接导入 CubeIDE。

## 下载到开发板

有 ST-LINK 时，用 CubeIDE 的 **Debug As → STM32 C/C++ Application**，调试接口选 SWD。SWDIO 和 SWCLK 分别接 PA13 和 PA14，GND 共地，探头带 VTref 时接板端 3V3。若停在 `main`，按 F8 继续。

通过板载 CH340 下载时，关闭占用 COM 口的程序。将 BOOT0 置 1、BOOT1 置 0，按 RST。在 STM32CubeProgrammer 选 **UART**、对应的 **COM 口**、波特率 **115200** 和校验 **Even**，连接后下载 `Release\CPU_OLED.hex` 并校验。完成后将 BOOT0 恢复为 0，再按 RST。[ST 系统引导说明](https://www.st.com/resource/en/application_note/an2606-introduction-to-system-memory-boot-mode-stmicroelectronics.pdf#page=120)

## 发送实时数据

沿用 v1.1.0 和 v2.0.0 的 Windows 发送端及串口协议，应用参数为 115200、8N1、无流控。用管理员终端运行，末尾替换为实际 COM 口。已有开机自启动的电脑可沿用原任务。

```powershell
& 'D:\STM32Workspace\CPU_OLED\pc\CpuOledSender.exe' COM6
```

`Ctrl+C` 停止发送。`--probe` 可打印三组样本。CPU 占用率来自 Windows 系统计时，CPU Package 温度来自 LibreHardwareMonitor，GPU 占用率和温度来自 NVIDIA NVML。[Microsoft CPU 时间接口](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getsystemtimes) · [LibreHardwareMonitor v0.9.6](https://github.com/LibreHardwareMonitor/LibreHardwareMonitor/releases/tag/v0.9.6) · [NVIDIA NVML](https://docs.nvidia.com/deploy/nvml-api/latest/nvml-api-reference.html)

## 实物验收

1. 上电后确认同屏出现 `CPU`、`GPU`、`ROOM` 和 `CPU LOAD %`。固件读取屏驱动 ID，识别 ILI9341 或 ST7789 后才点亮背光。若无画面，先断电确认插座方向并重新上电，再检查屏的驱动芯片型号。
2. 启动发送端，确认 CPU 和 GPU 都显示百分比和温度。等待 DHT11 出现室温和 %RH。
3. 观察曲线从右侧陆续填入。运行超过 60 秒后，旧曲线逐秒移出左侧。
4. 暂停发送几秒再恢复。CPU 和 GPU 卡片应自动恢复读数，曲线保留停收时段的空缺，ROOM 卡片继续更新。
