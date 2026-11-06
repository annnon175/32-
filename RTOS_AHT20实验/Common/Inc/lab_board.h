#ifndef LAB_BOARD_H
#define LAB_BOARD_H
#include <stdint.h>

/* 应用只用这几个板级函数，HAL和电脑执行环境各有一份实现。 */
void Board_Init(void);
void Board_StartOSTick(void);
void Board_LED(uint8_t led, uint8_t on);
void Board_UART(const char *text);
void Board_DelayMs(uint32_t ms);
uint32_t Board_Millis(void);
int Board_I2C_Write(const uint8_t *data, uint16_t size);
int Board_I2C_Read(uint8_t *data, uint16_t size);
void Board_Panic(uint32_t error);
void Lab_Start(void);
void Lab_PrintSensor(void);

#ifndef LAB_MODE
#define LAB_MODE 1
#endif
#define LAB_USE_OS (LAB_MODE != 2)
#define AHT20_ADDR 0x38U
#define I2C_TIMEOUT_MS 30U

#endif
