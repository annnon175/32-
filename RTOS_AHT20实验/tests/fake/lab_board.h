#ifndef TEST_LAB_BOARD_H
#define TEST_LAB_BOARD_H
#include <stdint.h>
int Board_I2C_Write(const uint8_t *bytes, uint16_t count);
int Board_I2C_Read(uint8_t *bytes, uint16_t count);
void Board_DelayMs(uint32_t ms);
uint32_t Board_Millis(void);
#endif
