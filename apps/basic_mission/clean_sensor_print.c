#include <stdio.h>
#include <stdlib.h>

#include "../../modules/bme680_protoseed/include/bme680_protoseed.h"
#include "../../modules/mpu6050/include/mpu6050.h"
#include "../../modules/mcp9808/include/mcp9808.h"

#include "ztimer.h"


void print_mpu(mpu6050_t *imu){
    mpu6050_data_t d;

    if (mpu6050_read(imu, &d) == 0) {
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
}

void print_mcp(mcp9808_t *mcp){
    int32_t temp_centi = 0;
    if (mcp9808_read_centi_c(mcp, &temp_centi) == 0) {
        printf("MCP9808 Temperature : %s%ld.%02ld deg C\n",
                (temp_centi < 0) ? "-" : "",
                (long)(labs(temp_centi) / 100),
                (long)(labs(temp_centi) % 100));
    } else {
        puts("MCP9808 : erreur lecture I2C");
    }
}

void print_bme(bme680_t *dev){
    bme680_protoseed_data_t meas;
    if (bme680_protoseed_read(dev, &meas) == 0) {
        printf("BME680 -> Temp: %.2f deg C | Pression: %.2f hPa | Humidite: %.2f %%\n",
                (double)meas.temperature_c,
                (double)meas.pressure_hpa,
                (double)meas.humidity_pct);
    } else {
        puts("BME680 : erreur lecture");
    }
}