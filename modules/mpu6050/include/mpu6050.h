#ifndef MPU6050_H
#define MPU6050_H

#include <stdint.h>
#include "periph/i2c.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef MPU6050_ADDR
#define MPU6050_ADDR    (0x68)
#endif

typedef struct {
    i2c_t dev;
    uint8_t addr;
    uint32_t last_ms;
    int32_t angle_x_ddeg; /* dixiemes de deg */
    int32_t angle_y_ddeg;
    int32_t angle_z_ddeg;
} mpu6050_t;

typedef struct {
    int32_t ax_cms2;      /* centiemes de m/s2 */
    int32_t ay_cms2;
    int32_t az_cms2;
    int32_t gx_ddeg;      /* vitesse angulaire en dixiemes de deg/s */
    int32_t gy_ddeg;
    int32_t gz_ddeg;
    int32_t angle_x_ddeg; /* angle cumule en dixiemes de deg */
    int32_t angle_y_ddeg;
    int32_t angle_z_ddeg;
} mpu6050_data_t;

int mpu6050_init(mpu6050_t *sensor, i2c_t dev, uint8_t addr, uint8_t *who_am_i);
int mpu6050_read(mpu6050_t *sensor, mpu6050_data_t *data);

#ifdef __cplusplus
}
#endif

#endif /* MPU6050_H */
