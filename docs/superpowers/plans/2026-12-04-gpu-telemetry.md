# CPU OLED v1.1.0 GPU 监视实施计划

> **For agentic workers:** Use superpowers:executing-plans and test-driven development to implement this plan task-by-task.

**目标**是在 OLED 上实时同屏显示 CPU、GPU 占用率和温度，延续初版的断流处理。

**架构**沿用 CubeMX、CubeIDE、SSD1306、CH340 和 115200 8N1。Windows 每秒发送独立的 CPU 与 GPU 数据帧，经两份独立的 UART 样本和计时状态送到同一画面。

**设计**见 `../specs/2026-12-04-gpu-telemetry-design.md`。

## 固件

- [x] 用现有模拟 UART/OLED 测试复现连发 GPU 帧无法显示。覆盖独立过期、坏帧、零值和恢复。
- [x] 在 `Hardware/CPU_OLED` 中接收 CPU 和 GPU 帧，分别记录接收时刻。在前台用同一次快照的时钟判断超时。
- [x] 更新屏幕测试和布局。检查上下两组最大值、单行缺数、WAIT 和 NO DATA。
- [x] 用 CubeIDE 编译 Debug 和 Release，导出新版 HEX。

## Windows 发送端

- [x] 测试 GPU 帧编码与异常数据拒绝。确认原 CPU 帧相同。
- [x] 在 `pc/GpuTelemetry.cs` 用 NVML 采集 GPU 核心占用率和温度。更新发送端和只读探测模式，每秒发送两条可用的独立帧。
- [x] 编译并试读 NVIDIA 实时数据。更新说明并验证共享模块和项目入口。提交本地版本并标记 `v1.1.0`。
