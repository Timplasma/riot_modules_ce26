#include <stdint.h>

#include "../../modules/bme680_protoseed/include/bme680_protoseed.h"
#include "../../modules/mpu6050/include/mpu6050.h"
#include "../../modules/mcp9808/include/mcp9808.h"

void print_mpu(const mpu6050_data_t *data);

void print_mcp(int32_t temperature_centi_c);

void print_bme(const bme680_protoseed_data_t *data);