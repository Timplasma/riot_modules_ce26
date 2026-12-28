#include "mcp9808.h"

#define REG_TEMP        (0x05)
#define REG_MANUF_ID    (0x06)
#define REG_DEVICE_ID   (0x07)

// Lit un registre de 16 bits et recompose sa valeur dans l'ordre big-endian.
static int read_u16_be(i2c_t dev, uint8_t addr, uint8_t reg, uint16_t *val)
{
    uint8_t buf[2];

    // Reserve le bus pendant l'acces au capteur, puis le libere apres la lecture.
    i2c_acquire(dev);
    int res = i2c_read_regs(dev, addr, reg, buf, 2, 0);
    i2c_release(dev);
    if (res < 0) {
        return -1;
    }

    *val = ((uint16_t)buf[0] << 8) | buf[1];
    return 0;
}

// Configure le capteur et verifie ses identifiants fabricant et appareil.
int mcp9808_init(mcp9808_t *sensor, i2c_t dev, uint8_t addr)
{
    sensor->dev = dev;
    sensor->addr = addr;

    // Les identifiants attendus permettent de confirmer la presence d'un MCP9808.
    uint16_t manuf = 0;
    uint16_t dev_id = 0;

    if (read_u16_be(dev, addr, REG_MANUF_ID, &manuf) < 0 ||
        read_u16_be(dev, addr, REG_DEVICE_ID, &dev_id) < 0) {
        return -1;
    }

    // Retourne -2 si les valeurs lues ne correspondent pas au MCP9808.
    return (manuf == 0x0054 && dev_id == 0x0400) ? 0 : -2;
}

// Lit la temperature et la retourne en centiemes de degre Celsius.
int mcp9808_read_centi_c(const mcp9808_t *sensor, int32_t *temp_centi)
{
    uint16_t raw = 0;
    if (read_u16_be(sensor->dev, sensor->addr, REG_TEMP, &raw) < 0) {
        return -1;
    }

    // Les 12 bits de poids faible representent la temperature par pas de 0,0625 C.
    int32_t t = ((int32_t)(raw & 0x0FFF) * 625) / 100;

    // Le bit 12 indique une temperature negative ; le format utilise un decalage de 256 C.
    if ((raw & 0x1000) != 0) {
        t -= 25600;
    }

    *temp_centi = t;
    return 0;
}
