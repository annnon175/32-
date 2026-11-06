#include "aht20.h"
#include "lab_board.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* 用固定数据帧和有序总线脚本验证协议，不假装电脑上接了传感器。 */
static const uint8_t frame_25c_50rh[7] = {0x08,0x80,0x00,0x06,0x00,0x00,0xA6};
static const uint8_t frame_negative[7] = {0x08,0xC0,0x00,0x03,0x00,0x00,0x08};
static const uint8_t frame_zero[7] = {0x08,0x00,0x00,0x00,0x00,0x00,0xB0};
static const uint8_t frame_max[7] = {0x08,0xFF,0xFF,0xFF,0xFF,0xFF,0x92};
static const uint8_t status_cmd[1] = {0x71};
static const uint8_t calibrate[3] = {0xBE,0x08,0x00};
static const uint8_t measure[3] = {0xAC,0x33,0x00};

typedef struct {
    char type;
    uint16_t count;
    uint8_t bytes[7];
    int result;
    uint32_t delay;
} Step;

static Step steps[100];
static unsigned count, cursor, passed;
static uint32_t tick;

static void reset(void)
{
    memset(steps, 0, sizeof(steps));
    count = cursor = 0;
    tick = 0;
}

static void bus(char type, const uint8_t *bytes, uint16_t len, int result)
{
    Step *step = &steps[count++];
    assert(count <= sizeof(steps) / sizeof(steps[0]));
    step->type = type;
    step->count = len;
    step->result = result;
    if (bytes) memcpy(step->bytes, bytes, len);
}

static void delay(uint32_t ms)
{
    Step *step = &steps[count++];
    assert(count <= sizeof(steps) / sizeof(steps[0]));
    step->type = 'D';
    step->delay = ms;
}

static void status(uint8_t value)
{
    bus('W', status_cmd, 1, 0);
    bus('R', &value, 1, 0);
}

static void done(const char *name)
{
    assert(cursor == count);
    ++passed;
    printf("PASS %s\n", name);
}

int Board_I2C_Write(const uint8_t *bytes, uint16_t len)
{
    Step *step;
    assert(cursor < count);
    step = &steps[cursor++];
    assert(step->type == 'W' && step->count == len);
    assert(memcmp(step->bytes, bytes, len) == 0);
    return step->result;
}

int Board_I2C_Read(uint8_t *bytes, uint16_t len)
{
    Step *step;
    assert(cursor < count);
    step = &steps[cursor++];
    assert(step->type == 'R' && step->count == len);
    if (!step->result) memcpy(bytes, step->bytes, len);
    return step->result;
}

void Board_DelayMs(uint32_t ms)
{
    Step *step;
    assert(cursor < count);
    step = &steps[cursor++];
    assert(step->type == 'D' && step->delay == ms);
    tick += ms;
}

uint32_t Board_Millis(void) { return tick; }

int main(void)
{
    AHT20_Data data;
    uint8_t raw[7];
    unsigned i;

    reset();
    assert(AHT20_Decode(frame_25c_50rh, &data) == AHT20_OK);
    assert(data.temperature_x100 == 2500 && data.humidity_x100 == 5000);
    done("decode_known_25C_50RH");

    reset();
    assert(AHT20_Decode(frame_negative, &data) == AHT20_OK);
    assert(data.temperature_x100 == -1250 && data.humidity_x100 == 7500);
    done("decode_negative_temperature");

    reset();
    assert(AHT20_Decode(frame_zero, &data) == AHT20_OK);
    assert(data.temperature_x100 == -5000 && data.humidity_x100 == 0);
    done("decode_lower_raw_endpoint");

    reset();
    assert(AHT20_Decode(frame_max, &data) == AHT20_OK);
    assert(data.temperature_x100 == 15000 && data.humidity_x100 == 10000);
    done("decode_upper_raw_endpoint_no_overflow");

    reset();
    memcpy(raw, frame_25c_50rh, 7);
    raw[4] ^= 0x01;
    data.temperature_x100 = 1234; data.humidity_x100 = 4321;
    assert(AHT20_Decode(raw, &data) == AHT20_ERR_CRC);
    assert(data.temperature_x100 == 1234 && data.humidity_x100 == 4321);
    done("crc_failure_preserves_previous_value");

    reset();
    raw[0] = 0x88;
    assert(AHT20_Decode(raw, &data) == AHT20_ERR_BUSY);
    done("decode_rejects_busy_frame");

    reset();
    raw[0] = 0;
    assert(AHT20_Decode(raw, &data) == AHT20_ERR_CALIBRATION);
    done("decode_rejects_uncalibrated_frame");

    reset(); delay(100); status(0x18);
    assert(AHT20_Init() == AHT20_OK);
    done("init_already_calibrated_command_order");

    reset(); delay(100); status(0);
    bus('W', calibrate, 3, 0); delay(10); status(0x08);
    assert(AHT20_Init() == AHT20_OK);
    done("init_calibrates_then_checks_status");

    reset(); delay(100); status(0x88); delay(10); status(0x08);
    assert(AHT20_Init() == AHT20_OK);
    done("init_busy_then_ready");

    reset(); delay(100); bus('W', status_cmd, 1, 1);
    assert(AHT20_Init() == AHT20_ERR_BUS);
    done("init_status_write_failure");

    reset(); delay(100); bus('W', status_cmd, 1, 0); bus('R', 0, 1, 1);
    assert(AHT20_Init() == AHT20_ERR_BUS);
    done("init_status_read_failure");

    reset(); delay(100); status(0); bus('W', calibrate, 3, 1);
    assert(AHT20_Init() == AHT20_ERR_BUS);
    done("init_calibration_command_failure");

    reset(); delay(100); status(0); bus('W', calibrate, 3, 0); delay(10); status(0);
    assert(AHT20_Init() == AHT20_ERR_CALIBRATION);
    done("init_calibration_bit_stays_clear");

    reset(); delay(100);
    for (i = 0; i <= 20; ++i) { status(0x88); if (i < 20) delay(10); }
    assert(AHT20_Init() == AHT20_ERR_BUSY);
    assert(tick == 300);
    done("init_busy_timeout_200ms");

    reset(); bus('W', measure, 3, 0); delay(80); bus('R', frame_25c_50rh, 7, 0);
    assert(AHT20_Read(&data) == AHT20_OK);
    assert(data.temperature_x100 == 2500 && data.humidity_x100 == 5000);
    done("measurement_trigger_wait_read_order");

    reset(); bus('W', measure, 3, 1);
    assert(AHT20_Read(&data) == AHT20_ERR_BUS);
    done("measurement_trigger_failure");

    reset(); bus('W', measure, 3, 0); delay(80); bus('R', 0, 7, 1);
    assert(AHT20_Read(&data) == AHT20_ERR_BUS);
    done("measurement_read_failure");

    reset(); memcpy(raw, frame_25c_50rh, 7); raw[0] |= 0x80;
    bus('W', measure, 3, 0); delay(80); bus('R', raw, 7, 0); delay(10);
    bus('R', frame_25c_50rh, 7, 0);
    assert(AHT20_Read(&data) == AHT20_OK && tick == 90);
    done("measurement_busy_then_ready");

    reset(); bus('W', measure, 3, 0); delay(80);
    for (i = 0; i <= 12; ++i) { bus('R', raw, 7, 0); if (i < 12) delay(10); }
    assert(AHT20_Read(&data) == AHT20_ERR_BUSY && tick == 200);
    done("measurement_busy_timeout_200ms");

    reset(); memcpy(raw, frame_25c_50rh, 7); raw[6] ^= 0x80;
    bus('W', measure, 3, 0); delay(80); bus('R', raw, 7, 0);
    assert(AHT20_Read(&data) == AHT20_ERR_CRC);
    done("measurement_crc_error");

    reset(); tick = 0xFFFFFFF0U;
    bus('W', measure, 3, 0); delay(80); bus('R', frame_negative, 7, 0);
    assert(AHT20_Read(&data) == AHT20_OK && tick == 64U);
    done("measurement_tick_wraparound");

    printf("TOTAL %u passed\n", passed);
    return 0;
}
