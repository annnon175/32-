#include <stdint.h>

/* 只在Keil Simulator里观察的两条逻辑信号，不操作PB6/PB7。
   用软件I2C的逐位流程演示AHT20测量命令，ACK由本时序模型给出。 */
volatile uint32_t SCL = 1;
volatile uint32_t SDA = 1;
volatile uint32_t CurrentByte;
volatile uint32_t Completed;

#define SYST_CTRL (*(volatile uint32_t *)0xE000E010)
#define SYST_LOAD (*(volatile uint32_t *)0xE000E014)
#define SYST_VAL  (*(volatile uint32_t *)0xE000E018)

/* Keil的CPU时钟设为64MHz。这里用核心SysTick等待，未开启中断。
   半周期设为5us；函数和变量写入也有耗时，实际频率用逻辑分析仪测量。 */
static void WaitUs(uint32_t us)
{
    SYST_LOAD = 64U * us - 1U;
    SYST_VAL = 0;
    SYST_CTRL = 5;
    while ((SYST_CTRL & (1U << 16)) == 0) {}
    SYST_CTRL = 0;
}

void SystemInit(void) {}  /* 纯软件仿真，不配置STM32时钟和外设。 */

static void Start(void)
{
    SDA = 1; SCL = 1;
    WaitUs(5);
    SDA = 0;              /* SCL高期间SDA下降，产生START。 */
    WaitUs(5);
    SCL = 0;
}

static void SendByte(uint8_t data)
{
    uint8_t bit;
    CurrentByte = data;
    for (bit = 0; bit < 8; ++bit) {
        SDA = (data >> 7) & 1U; /* 最高位先发；SCL低时改变数据。 */
        data <<= 1;
        WaitUs(5);
        SCL = 1;               /* SCL高期间保持数据稳定。 */
        WaitUs(5);
        SCL = 0;
    }
    SDA = 0;                   /* 第9个时钟：模型中的从机拉低ACK。 */
    WaitUs(5);
    SCL = 1;
    WaitUs(5);
    SCL = 0;
    SDA = 1;
}

static void Stop(void)
{
    SDA = 0;
    WaitUs(5);
    SCL = 1;
    WaitUs(5);
    SDA = 1;              /* SCL高期间SDA上升，产生STOP。 */
    WaitUs(5);
}

int main(void)
{
    WaitUs(10);
    Start();
    SendByte(0x70);        /* AHT20七位地址0x38，加写方向位0。 */
    SendByte(0xAC);        /* 触发测量命令。 */
    SendByte(0x33);
    SendByte(0x00);
    Stop();
    Completed = 1;        /* 调试器在这里自动停止，保留完整波形。 */
    while (1) {}
}
