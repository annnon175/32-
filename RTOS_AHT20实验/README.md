# RTOS多任务与AHT20实验

STM32F103C8T6、STM32 HAL 和 uC/OS-III 实验代码。

## 先打开哪个

- 双击 `打开电脑演示.cmd`：查看三个模式、LED状态、时间轴和串口输出预览。
- 双击 `01_打开三任务工程.cmd`：两个灯独立闪烁，每2秒发欢迎语。
- 双击 `02_打开AHT20工程.cmd`：独立采集温湿度，每2秒输出一次。
- 双击 `03_打开RTOS采集工程.cmd`：两个灯和温湿度任务一起运行。

三个工程都已用本机Keil ARM Compiler 5及GCC编译通过，零错误、零警告。工程使用64KiB Flash、20KiB RAM，源码及依赖已放在本目录，移动时请保留整个文件夹。

Keil打开后：F7编译，选择CMSIS-DAP、SWD，下载后复位运行。不要选择Keil Simulator来代替开发板验证。电脑演示的执行环境另见下文。

## 接线

| 功能 | 接法 |
| --- | --- |
| LED1 | PC13板载灯，不加线；亮500ms、灭500ms |
| LED2 | PA0 → 330Ω电阻 → LED长脚，短脚 → GND；亮1500ms、灭1500ms |
| DAP下载 | SWDIO → PA13，SWCLK → PA14，GND → GND |
| DAP串口 | RXD → PA9，TXD → PA10，GND → GND |
| AHT20 | VCC → 3.3V，GND → GND，SCL → PB6，SDA → PB7 |

BOOT0置0，开发板可用USB供电。串口为115200、8N1、GBK（兼容XCOM默认中文显示）。I2C速率100kHz，SCL/SDA需要上拉到3.3V，通常模块自带上拉。详细步骤见 `docs/接线与演示.md`。

## 从哪里看懂代码

1. 三个工程各自的 `main.c` 只负责初始化和启动。
2. `Common/Src/app_tasks.c` 是重点：两个LED任务、一个串口/采样任务，以及创建任务的过程。`LAB_MODE`由工程配置指定，1/2/3分别对应三个工程。
3. `Common/Src/aht20.c` 按初始化、触发测量、等待转换、读取、CRC检查、数据换算的顺序写。
4. `Common/Src/board_stm32.c` 集中放时钟、GPIO、串口和I2C配置。
5. `Common/Config` 放内核配置，`Common/Middlewares` 是官方内核及CPU端口；初学时不用逐行读内核。

本工程使用内部HSI产生64MHz主时钟，不依赖外部晶振。SysTick为1kHz，PendSV直接进入官方上下文切换汇编。传感器转换等待在RTOS版本中使用OS延时。

## 电脑演示是什么

默认回放 `电脑演示/trace_mode1.json` 至 `trace_mode3.json`。这些记录由同一份应用C代码在QEMU的Cortex-M3环境中运行产生，模式1/3实际运行uC/OS-III调度器，模式2独立轮询。板级接口改为虚拟LED和软件AHT20数据帧，温湿度用于软件演示。

网页不占用COM口。直接打开HTML也能做逻辑预演；通过CMD启动本机服务才能自动读取JSON记录。已附执行记录，平时看演示不需要安装QEMU。

重建软件记录：安装Arm GNU工具链和QEMU ARM后运行 `python scripts/run_kernel_demo.py`；QEMU当前查找位置为 `E:/Tools/qemu-arm/qemu-system-arm.exe`。脚本会把周期检查结果写入 `过程记录/QEMU验证.json`。

## 编译与检查

- Keil：打开 `.uvprojx`，使用ARM Compiler 5；本机已装在 `C:/Keil_v5`。
- GCC：运行某个工程目录的 `build.ps1`，或 `python scripts/build.py --project 01_UCOS_ThreeTasks`。
- AHT20原生C测试：`python tests/run_aht20_tests.py`，22项通过，覆盖已知帧、负温度、CRC、校准、Busy、总线错误、计数回绕。
- 运行 `python scripts/validate_builds.py` 可批量检查三个固件工程，构建结果写入 `过程记录`。

## Keil I2C 时序演示

打开 `电脑演示/Keil_I2C波形/I2C_LogicAnalyzer.uvprojx`，编译后用 Simulator 进入调试。打开 View → Analysis Windows → Logic Analyzer，运行后查看 `SCL` 和 `SDA`。这个工程以软件信号演示 AHT20 的写地址、触发测量命令、ACK 和起止条件。

## 开源来源

内核来源：Weston Embedded 的 uC-OS3、uC-CPU、uC-LIB，提交版本见 `过程记录/依赖版本.json`。各组件保留原始许可证；STM32 HAL/CMSIS保留原文件版权信息。
