#include "lab_board.h"
#include "aht20.h"
#if LAB_USE_OS
#include "os.h"
#endif

/* 调试时可直接在Keil Watch里看这几个计数。 */
volatile uint32_t g_led1_runs, g_led2_runs, g_serial_runs;
volatile uint32_t g_sample_starts, g_samples_ok, g_sensor_errors;
volatile uint32_t g_last_sample_start, g_last_sample_done;
volatile uint32_t g_task_error;
static uint8_t sensor_ready;

/* 小整数转字符串，省掉printf的浮点及动态内存依赖。返回结尾位置，方便接着写。 */
static char *WriteNumber(char *out, uint32_t value, uint8_t digits)
{
    char reversed[10];
    uint8_t count = 0;
    do { reversed[count++] = (char)('0' + value % 10U); value /= 10U; } while (value);
    while (count < digits) reversed[count++] = '0';
    while (count) *out++ = reversed[--count];
    *out = 0;
    return out;
}

static char *WriteText(char *out, const char *text)
{
    while (*text) *out++ = *text++;
    *out = 0;
    return out;
}

void Lab_PrintSensor(void)
{
    AHT20_Data data;
    int result;
    char line[110];
    char *out = line;
    int32_t magnitude;

    ++g_sample_starts;
    g_last_sample_start = Board_Millis();
    if (!sensor_ready) sensor_ready = (uint8_t)(AHT20_Init() == AHT20_OK);
    result = sensor_ready ? AHT20_Read(&data) : AHT20_ERR_BUS;
    if (result != AHT20_OK) {
        ++g_sensor_errors;
        sensor_ready = 0;
        out = WriteText(out, "AHT20 error=");
        out = WriteNumber(out, (uint32_t)result, 1);
        out = WriteText(out, ", sample=");
        out = WriteNumber(out, g_sample_starts, 1);
        (void)WriteText(out, "\r\n");
    } else {
        ++g_samples_ok;
        magnitude = data.temperature_x100 < 0 ? -data.temperature_x100 : data.temperature_x100;
        /* 不链接printf浮点，负温度小数也不会丢符号。 */
        out = WriteText(out, "T=");
        if (data.temperature_x100 < 0) *out++ = '-';
        out = WriteNumber(out, (uint32_t)magnitude / 100U, 1);
        *out++ = '.';
        out = WriteNumber(out, (uint32_t)magnitude % 100U, 2);
        out = WriteText(out, " C, RH=");
        out = WriteNumber(out, data.humidity_x100 / 100U, 1);
        *out++ = '.';
        out = WriteNumber(out, data.humidity_x100 % 100U, 2);
        (void)WriteText(out, " %\r\n");
    }
    g_last_sample_done = Board_Millis();
    Board_UART(line);
}

#if LAB_USE_OS
static OS_TCB start_tcb, led1_tcb, led2_tcb, serial_tcb;
static CPU_STK start_stack[192], led1_stack[128], led2_stack[128], serial_stack[384];

static void CheckOS(OS_ERR error)
{
    if (error != OS_ERR_NONE) {
        g_task_error = (uint32_t)error;
        Board_Panic((uint32_t)error);
    }
}

static void LED1_Task(void *arg)
{
    OS_ERR error;
    uint8_t on = 1;
    (void)arg;
    while (1) {
        Board_LED(1, on);
        ++g_led1_runs;
        on = (uint8_t)!on;
        /* 翻转间隔500ms，所以一次完整亮灭为1s。延时期间CPU执行其他任务。 */
        OSTimeDly(500, OS_OPT_TIME_PERIODIC, &error);
        CheckOS(error);
    }
}

static void LED2_Task(void *arg)
{
    OS_ERR error;
    uint8_t on = 1;
    (void)arg;
    while (1) {
        Board_LED(2, on);
        ++g_led2_runs;
        on = (uint8_t)!on;
        OSTimeDly(1500, OS_OPT_TIME_PERIODIC, &error);
        CheckOS(error);
    }
}

static void Serial_Task(void *arg)
{
    OS_ERR error;
    (void)arg;
#if LAB_MODE == 3
    sensor_ready = (uint8_t)(AHT20_Init() == AHT20_OK);
#endif
    while (1) {
        /* 绝对周期延时：AHT20转换耗时不会累加到下一次2秒周期。 */
        OSTimeDly(2000, OS_OPT_TIME_PERIODIC, &error);
        CheckOS(error);
        ++g_serial_runs;
#if LAB_MODE == 1
        /* XCOM默认按GBK显示。源码仍为UTF-8，中文用固定GBK字节发送，
           这样Keil和GCC编译出的串口字节一致：欢迎来到RTOS多任务环境！ */
        Board_UART("hello uC/OS! "
                   "\xBB\xB6\xD3\xAD\xC0\xB4\xB5\xBD" "RTOS"
                   "\xB6\xE0\xC8\xCE\xCE\xF1\xBB\xB7\xBE\xB3\xA3\xA1" "\r\n");
#else
        Lab_PrintSensor();
#endif
    }
}

static void Start_Task(void *arg)
{
    OS_ERR error;
    (void)arg;
    Board_StartOSTick();
    OSTaskCreate(&led1_tcb, "LED1_1s", LED1_Task, 0, 5,
                 led1_stack, 16, 128, 0, 0, 0,
                 OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR, &error);
    CheckOS(error);
    OSTaskCreate(&led2_tcb, "LED2_3s", LED2_Task, 0, 6,
                 led2_stack, 16, 128, 0, 0, 0,
                 OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR, &error);
    CheckOS(error);
    OSTaskCreate(&serial_tcb, "Serial_2s", Serial_Task, 0, 7,
                 serial_stack, 48, 384, 0, 0, 0,
                 OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR, &error);
    CheckOS(error);
    /* 启动任务只创建其他任务，随后删除自己。应用长期运行的是上面三个任务。 */
    OSTaskDel(0, &error);
    CheckOS(error);
}

void Lab_Start(void)
{
    OS_ERR error;
    CPU_Init();
    OSInit(&error);
    CheckOS(error);
    OSTaskCreate(&start_tcb, "Start", Start_Task, 0, 3,
                 start_stack, 24, 192, 0, 0, 0,
                 OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR, &error);
    CheckOS(error);
    OSStart(&error);
    Board_Panic((uint32_t)error);
}
#else
void Lab_Start(void)
{
    uint32_t next_sample;
    sensor_ready = (uint8_t)(AHT20_Init() == AHT20_OK);
    next_sample = Board_Millis() + 2000U;
    while (1) {
        if ((int32_t)(Board_Millis() - next_sample) >= 0) {
            next_sample += 2000U;
            Lab_PrintSensor();
        }
    }
}
#endif
