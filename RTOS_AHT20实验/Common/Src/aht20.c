#include "aht20.h"
#include "lab_board.h"

/* 命令与换算按奥松AHT20产品手册V1.2第9页：
   0x71读状态，BE 08 00校准，AC 33 00触发一次测量。
   总线地址0x38和30ms通信超时由Board_I2C接口统一处理。 */
#define AHT20_BUSY          0x80U
#define AHT20_CALIBRATED    0x08U
#define CONVERSION_WAIT_MS  80U
#define READY_TIMEOUT_MS    200U

static uint8_t crc8(const uint8_t *bytes, uint8_t count)
{
    uint8_t crc = 0xFFU;
    uint8_t i, bit;
    for (i = 0; i < count; ++i) {
        crc ^= bytes[i];
        for (bit = 0; bit < 8U; ++bit) {
            if (crc & 0x80U) crc = (uint8_t)((crc << 1) ^ 0x31U);
            else crc = (uint8_t)(crc << 1);
        }
    }
    return crc;
}

/* 查询状态只读一个字节，不把状态字节误当成测量数据。 */
static int read_status(uint8_t *status)
{
    const uint8_t command = 0x71U;
    if (Board_I2C_Write(&command, 1U) != 0) return AHT20_ERR_BUS;
    if (Board_I2C_Read(status, 1U) != 0) return AHT20_ERR_BUS;
    return AHT20_OK;
}

static int wait_ready(uint8_t *status)
{
    uint32_t start = Board_Millis();
    int result;
    do {
        result = read_status(status);
        if (result != AHT20_OK) return result;
        if (!(*status & AHT20_BUSY)) return AHT20_OK;
        if ((uint32_t)(Board_Millis() - start) >= READY_TIMEOUT_MS)
            return AHT20_ERR_BUSY;
        Board_DelayMs(10U);
    } while (1);
}

int AHT20_Init(void)
{
    const uint8_t calibrate[] = {0xBEU, 0x08U, 0x00U};
    uint8_t status;
    int result;
    Board_DelayMs(100U); /* V1.2要求至少40ms，这里留100ms给上电稳定。 */
    result = wait_ready(&status);
    if (result != AHT20_OK) return result;
    if (status & AHT20_CALIBRATED) return AHT20_OK;

    if (Board_I2C_Write(calibrate, sizeof(calibrate)) != 0)
        return AHT20_ERR_BUS;
    Board_DelayMs(10U);
    result = wait_ready(&status);
    if (result != AHT20_OK) return result;
    return (status & AHT20_CALIBRATED) ? AHT20_OK : AHT20_ERR_CALIBRATION;
}

int AHT20_Decode(const uint8_t raw[7], AHT20_Data *data)
{
    uint32_t humidity, temperature;
    if (raw[0] & AHT20_BUSY) return AHT20_ERR_BUSY;
    if (!(raw[0] & AHT20_CALIBRATED)) return AHT20_ERR_CALIBRATION;
    if (crc8(raw, 6U) != raw[6]) return AHT20_ERR_CRC;

    /* 湿度占20位，温度也占20位，二者共用raw[3]这个字节。 */
    humidity = ((uint32_t)raw[1] << 12) | ((uint32_t)raw[2] << 4) | (raw[3] >> 4);
    temperature = ((uint32_t)(raw[3] & 0x0FU) << 16) |
                  ((uint32_t)raw[4] << 8) | raw[5];

    /* RH = 原始值 / 2^20 * 100%；T = 原始值 / 2^20 * 200 - 50℃。
       先扩成64位再乘，避免放大到百分位时32位乘法溢出。 */
    data->humidity_x100 = (uint16_t)(((uint64_t)humidity * 10000U + 524288U) >> 20);
    data->temperature_x100 = (int32_t)(((uint64_t)temperature * 20000U + 524288U) >> 20) - 5000;
    return AHT20_OK;
}

int AHT20_Read(AHT20_Data *data)
{
    const uint8_t measure[] = {0xACU, 0x33U, 0x00U};
    uint8_t raw[7];
    uint32_t start;
    if (Board_I2C_Write(measure, sizeof(measure)) != 0)
        return AHT20_ERR_BUS;
    start = Board_Millis();
    /* RTOS下Board_DelayMs会阻塞当前任务并让出CPU，两个LED仍可运行。 */
    Board_DelayMs(CONVERSION_WAIT_MS);
    do {
        if (Board_I2C_Read(raw, sizeof(raw)) != 0) return AHT20_ERR_BUS;
        if (!(raw[0] & AHT20_BUSY)) return AHT20_Decode(raw, data);
        if ((uint32_t)(Board_Millis() - start) >= READY_TIMEOUT_MS)
            return AHT20_ERR_BUSY;
        Board_DelayMs(10U);
    } while (1);
}
