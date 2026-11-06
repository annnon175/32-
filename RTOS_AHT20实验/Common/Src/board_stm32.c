#include "stm32f1xx_hal.h"
#include "lab_board.h"
#if LAB_USE_OS
#include "os.h"
#endif
#include <string.h>

static UART_HandleTypeDef uart;
static I2C_HandleTypeDef i2c;

void Board_Panic(uint32_t error)
{
    (void)error;
    __disable_irq();
    while (1) {}
}

void Board_Init(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};
    GPIO_InitTypeDef gpio = {0};
    HAL_Init();
    /* HSI 8MHz / 2 * 16 = 64MHz；APB1=32MHz，APB2=64MHz。 */
    osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    osc.HSIState = RCC_HSI_ON;
    osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSI_DIV2;
    osc.PLL.PLLMUL = RCC_PLL_MUL16;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) Board_Panic(1);
    clk.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                    RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV2;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK) Board_Panic(2);

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_I2C1_CLK_ENABLE();
    HAL_NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
    /* 先写关闭电平，再切换输出模式；PA13/PA14保持SWD用途。 */
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET);
    gpio.Pin = GPIO_PIN_13;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &gpio);
    gpio.Pin = GPIO_PIN_0;
    HAL_GPIO_Init(GPIOA, &gpio);

    gpio.Pin = GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio);
    gpio.Pin = GPIO_PIN_10;
    gpio.Mode = GPIO_MODE_INPUT;
    HAL_GPIO_Init(GPIOA, &gpio);
    uart.Instance = USART1;
    uart.Init.BaudRate = 115200;
    uart.Init.WordLength = UART_WORDLENGTH_8B;
    uart.Init.StopBits = UART_STOPBITS_1;
    uart.Init.Parity = UART_PARITY_NONE;
    uart.Init.Mode = UART_MODE_TX_RX;
    uart.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    uart.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&uart) != HAL_OK) Board_Panic(3);

    /* 开漏输出配模块上的3.3V上拉，不把SDA/SCL配置成推挽。 */
    gpio.Pin = GPIO_PIN_6 | GPIO_PIN_7;
    gpio.Mode = GPIO_MODE_AF_OD;
    HAL_GPIO_Init(GPIOB, &gpio);
    i2c.Instance = I2C1;
    i2c.Init.ClockSpeed = 100000;
    i2c.Init.DutyCycle = I2C_DUTYCYCLE_2;
    i2c.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    if (HAL_I2C_Init(&i2c) != HAL_OK) Board_Panic(4);
#if LAB_USE_OS
    /* 内核启动前停SysTick；启动任务里再按1kHz配置。 */
    SysTick->CTRL = 0;
    SysTick->VAL = 0;
#endif
}

void Board_LED(uint8_t led, uint8_t on)
{
    if (led == 1) HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, on ? GPIO_PIN_RESET : GPIO_PIN_SET);
    else HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void Board_UART(const char *text)
{
    (void)HAL_UART_Transmit(&uart, (uint8_t *)text, (uint16_t)strlen(text), 100);
}

uint32_t Board_Millis(void)
{
#if LAB_USE_OS
    OS_ERR error;
    if (OSRunning == OS_STATE_OS_RUNNING) return (uint32_t)OSTimeGet(&error);
#endif
    return HAL_GetTick();
}

void Board_DelayMs(uint32_t ms)
{
#if LAB_USE_OS
    OS_ERR error;
    if (OSRunning == OS_STATE_OS_RUNNING) {
        if (ms != 0) OSTimeDly(ms, OS_OPT_TIME_DLY, &error);
        return;
    }
#endif
    HAL_Delay(ms);
}

void Board_StartOSTick(void)
{
#if LAB_USE_OS
    SysTick->VAL = 0;
    OS_CPU_SysTickInitFreq(SystemCoreClock);
#endif
}

void SysTick_Handler(void)
{
    HAL_IncTick();  /* HAL的超时判断仍有1ms时基。 */
#if LAB_USE_OS
    if (OSRunning == OS_STATE_OS_RUNNING) OS_CPU_SysTickHandler();
#endif
}

int Board_I2C_Write(const uint8_t *data, uint16_t size)
{
    return HAL_I2C_Master_Transmit(&i2c, AHT20_ADDR << 1, (uint8_t *)data,
                                   size, I2C_TIMEOUT_MS) == HAL_OK ? 0 : 1;
}
int Board_I2C_Read(uint8_t *data, uint16_t size)
{
    return HAL_I2C_Master_Receive(&i2c, AHT20_ADDR << 1, data,
                                  size, I2C_TIMEOUT_MS) == HAL_OK ? 0 : 1;
}
#if defined(__GNUC__)
void _init(void) {}
#endif
