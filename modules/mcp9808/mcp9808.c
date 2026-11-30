#include "mcp9808.h"

#define REG_TEMP        (0x05)
#define REG_MANUF_ID    (0x06)
#define REG_DEVICE_ID   (0x07)

static int read_u16_be(i2c_t dev, uint8_t addr, uint8_t reg, uint16_t *val)
{
    uint8_t buf[2];
    i2c_acquire(dev);
    int res = i2c_read_regs(dev, addr, reg, buf, 2, 0);
    i2c_release(dev);
    if (res < 0) {
        return -1;
    }
    *val = ((uint16_t)buf[0] << 8) | buf[1];
    return 0;
}

int mcp9808_init(mcp9808_t *sensor, i2c_t dev, uint8_t addr)
{
    sensor->dev = dev;
    sensor->addr = addr;

    uint16_t manuf = 0;
    uint16_t dev_id = 0;

    if (read_u16_be(dev, addr, REG_MANUF_ID, &manuf) < 0 ||
        read_u16_be(dev, addr, REG_DEVICE_ID, &dev_id) < 0) {
        return -1;
    }

    return (manuf == 0x0054 && dev_id == 0x0400) ? 0 : -2;
}

int mcp9808_read_centi_c(const mcp9808_t *sensor, int32_t *temp_centi)
{
    uint16_t raw = 0;
    if (read_u16_be(sensor->dev, sensor->addr, REG_TEMP, &raw) < 0) {
        return -1;
    }

    int32_t t = ((int32_t)(raw & 0x0FFF) * 625) / 100;
    if ((raw & 0x1000) != 0) {
        t -= 25600;
    }

    *temp_centi = t;
    return 0;
}
