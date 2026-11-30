#include "../../modules/bme680_protoseed/include/bme680_protoseed.h"
#include "../../modules/mpu6050/include/mpu6050.h"
#include "../../modules/mcp9808/include/mcp9808.h"

void print_mpu(mpu6050_t *imu);

void print_mcp(mcp9808_t *mcp);

void print_bme(bme680_t *dev);