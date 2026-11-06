/* 只供电脑执行：真实uC/OS内核运行在QEMU Cortex-M3，传感器由软件给定样例。 */
#include "lab_board.h"
#include "os.h"
#include <stdint.h>

static volatile uint32_t ticks;
static uint32_t trigger_tick, measurements;
uint32_t SystemCoreClock = 25000000U; /* MPS2 AN385 的25MHz系统时钟。 */

static void Print(const char *text)
{
    register uint32_t operation __asm("r0") = 4;
    register const char *argument __asm("r1") = text;
    __asm volatile("bkpt 0xab" : "+r"(operation) : "r"(argument) : "memory");
}

static char *Number(char *out, uint32_t value)
{
    char reversed[10];
    uint8_t count = 0;
    do { reversed[count++] = (char)('0'+value%10U); value /= 10U; } while (value);
    while (count) *out++ = reversed[--count];
    *out = 0;
    return out;
}

static void Event(const char *kind, uint32_t one, uint32_t two)
{
    char line[80], *out = line;
    const char *p;
    *out++ = 'E'; *out++ = ' ';
    out = Number(out, ticks); *out++ = ' ';
    for (p=kind; *p; ) *out++ = *p++;
    *out++ = ' '; out = Number(out, one);
    *out++ = ' '; out = Number(out, two);
    *out++ = '\n'; *out = 0;
    Print(line);
}

void Board_Panic(uint32_t error)
{
    Event("PANIC", error, 0);
    while (1) {}
}

void SystemInit(void) {}
void _init(void) {}

void Board_StartOSTick(void)
{
    *(volatile uint32_t *)0xE000E018 = 0;
    OS_CPU_SysTickInitFreq(SystemCoreClock);
}

void Board_Init(void)
{
    ticks = 0;
    Print("QEMU Cortex-M3; real uC/OS-III; software AHT20 samples\n");
#if LAB_MODE == 2
    *(volatile uint32_t *)0xE000E014 = SystemCoreClock/1000U-1U;
    *(volatile uint32_t *)0xE000E018 = 0;
    *(volatile uint32_t *)0xE000E010 = 7;
#endif
}

void Board_LED(uint8_t led, uint8_t on) { Event("LED",led,on); }

void Board_UART(const char *text)
{
    char line[24], *out = line;
    *out++ = 'U'; *out++ = ' ';
    out = Number(out,ticks); *out++ = ' '; *out = 0;
    Print(line);
    Print(text);
}

uint32_t Board_Millis(void) { return ticks; }

void Board_DelayMs(uint32_t ms)
{
#if LAB_USE_OS
    OS_ERR error;
    if (OSRunning == OS_STATE_OS_RUNNING) {
        OSTimeDly(ms,OS_OPT_TIME_DLY,&error);
        if (error != OS_ERR_NONE) Board_Panic((uint32_t)error);
        return;
    }
#endif
    {
        uint32_t start = ticks;
        while (ticks-start<ms) {}
    }
}

static uint8_t CRC(const uint8_t *data)
{
    uint8_t crc=0xFF,i,j;
    for(i=0;i<6;++i) {
        crc ^= data[i];
        for(j=0;j<8;++j) crc=(uint8_t)((crc&0x80)?(crc<<1)^0x31:(crc<<1));
    }
    return crc;
}

int Board_I2C_Write(const uint8_t *data, uint16_t size)
{
    if (size==3 && data[0]==0xAC) {
        trigger_tick=ticks;
        ++measurements;
        Event("TRIGGER",measurements,0);
    }
    return 0;
}

int Board_I2C_Read(uint8_t *data, uint16_t size)
{
    uint32_t humidity,temperature;
    if(size==1) { data[0]=0x18; return 0; }
    if(size!=7) return 1;
    /* 这是可复现的数字样例，不读取物理传感器。 */
    humidity=(uint32_t)((uint64_t)(4800U+measurements*80U)*1048576U/10000U);
    temperature=(uint32_t)((uint64_t)(7400U+measurements*20U)*1048576U/20000U);
    data[0]=(uint8_t)(ticks-trigger_tick<80U?0x98:0x18);
    data[1]=(uint8_t)(humidity>>12); data[2]=(uint8_t)(humidity>>4);
    data[3]=(uint8_t)((humidity<<4)|(temperature>>16));
    data[4]=(uint8_t)(temperature>>8); data[5]=(uint8_t)temperature;
    data[6]=CRC(data);
    return 0;
}

void SysTick_Handler(void)
{
    ++ticks;
#if LAB_USE_OS
    if(OSRunning==OS_STATE_OS_RUNNING) OS_CPU_SysTickHandler();
#endif
    if(ticks==12200U) {
        const uint32_t result[2]={0x20026,0};
        register uint32_t operation __asm("r0")=0x20;
        register const uint32_t *argument __asm("r1")=result;
        __asm volatile("bkpt 0xab" : "+r"(operation) : "r"(argument) : "memory");
    }
}
