#ifndef AHT20_H
#define AHT20_H

#include <stdint.h>

/* 温度、湿度放大100倍保存，串口显示时再拆成整数和小数。 */
typedef struct {
    int32_t temperature_x100;
    uint16_t humidity_x100;
} AHT20_Data;

enum {
    AHT20_OK = 0,
    AHT20_ERR_BUS = 1,
    AHT20_ERR_BUSY = 2,
    AHT20_ERR_CALIBRATION = 3,
    AHT20_ERR_CRC = 4
};

int AHT20_Init(void);
int AHT20_Read(AHT20_Data *data);
int AHT20_Decode(const uint8_t raw[7], AHT20_Data *data);

#endif
