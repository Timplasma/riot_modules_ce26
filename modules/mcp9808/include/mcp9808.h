#ifndef MCP9808_H
#define MCP9808_H

#include <stdint.h>
#include "periph/i2c.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef MCP9808_ADDR
#define MCP9808_ADDR    (0x18)
#endif

typedef struct {
    i2c_t dev;
    uint8_t addr;
} mcp9808_t;

int mcp9808_init(mcp9808_t *sensor, i2c_t dev, uint8_t addr);
int mcp9808_read_centi_c(const mcp9808_t *sensor, int32_t *temp_centi);

#ifdef __cplusplus
}
#endif

#endif /* MCP9808_H */
