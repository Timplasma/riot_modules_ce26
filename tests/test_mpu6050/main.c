#include <stdio.h>
#include <stdlib.h>
#include "mpu6050.h"
#include "ztimer.h"

int main(void)
{
    mpu6050_t imu;
    mpu6050_data_t d;
    uint8_t who_am_i = 0;

    ztimer_sleep(ZTIMER_MSEC, 500);
    puts("\n=== TEST MPU-6050 : ACCEL (m/s2) & GYRO (deg et deg/s) ===");

    if (mpu6050_init(&imu, I2C_DEV(0), MPU6050_ADDR, &who_am_i) == 0) {
        printf("MPU-6050 detecte ! WHO_AM_I = 0x%02X\n", who_am_i);
    } else {
        printf("Erreur init MPU-6050 (addr=0x%02X)\n", MPU6050_ADDR);
    }

    while (1) {
        if (mpu6050_read(&imu, &d) == 0) {
            printf("Accel (m/s2): X=%s%ld.%02ld Y=%s%ld.%02ld Z=%s%ld.%02ld | "
                   "Gyro (deg): X=%s%ld.%01ld Y=%s%ld.%01ld Z=%s%ld.%01ld "
                   "(%s%ld.%01ld, %s%ld.%01ld, %s%ld.%01ld deg/s)\n",
                   (d.ax_cms2 < 0) ? "-" : "", (long)(labs(d.ax_cms2) / 100), (long)(labs(d.ax_cms2) % 100),
                   (d.ay_cms2 < 0) ? "-" : "", (long)(labs(d.ay_cms2) / 100), (long)(labs(d.ay_cms2) % 100),
                   (d.az_cms2 < 0) ? "-" : "", (long)(labs(d.az_cms2) / 100), (long)(labs(d.az_cms2) % 100),
                   (d.angle_x_ddeg < 0) ? "-" : "", (long)(labs(d.angle_x_ddeg) / 10), (long)(labs(d.angle_x_ddeg) % 10),
                   (d.angle_y_ddeg < 0) ? "-" : "", (long)(labs(d.angle_y_ddeg) / 10), (long)(labs(d.angle_y_ddeg) % 10),
                   (d.angle_z_ddeg < 0) ? "-" : "", (long)(labs(d.angle_z_ddeg) / 10), (long)(labs(d.angle_z_ddeg) % 10),
                   (d.gx_ddeg < 0) ? "-" : "", (long)(labs(d.gx_ddeg) / 10), (long)(labs(d.gx_ddeg) % 10),
                   (d.gy_ddeg < 0) ? "-" : "", (long)(labs(d.gy_ddeg) / 10), (long)(labs(d.gy_ddeg) % 10),
                   (d.gz_ddeg < 0) ? "-" : "", (long)(labs(d.gz_ddeg) / 10), (long)(labs(d.gz_ddeg) % 10));
        } else {
            puts("Erreur lecture I2C MPU-6050");
        }
        ztimer_sleep(ZTIMER_MSEC, 200);
    }

    return 0;
}
