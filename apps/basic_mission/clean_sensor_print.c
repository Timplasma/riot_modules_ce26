#include <stdio.h>
#include <stdlib.h>

#include "../../modules/bme680_protoseed/include/bme680_protoseed.h"
#include "../../modules/mpu6050/include/mpu6050.h"
#include "../../modules/mcp9808/include/mcp9808.h"

#include "ztimer.h"


void print_mpu(const mpu6050_data_t *data){
    if (data != NULL) {
        printf("Accel (m/s2): X=%s%ld.%02ld Y=%s%ld.%02ld Z=%s%ld.%02ld | "
            "Gyro (deg): X=%s%ld.%01ld Y=%s%ld.%01ld Z=%s%ld.%01ld "
            "(%s%ld.%01ld, %s%ld.%01ld, %s%ld.%01ld deg/s)\n",
            (data->ax_cms2 < 0) ? "-" : "", (long)(labs(data->ax_cms2) / 100), (long)(labs(data->ax_cms2) % 100),
            (data->ay_cms2 < 0) ? "-" : "", (long)(labs(data->ay_cms2) / 100), (long)(labs(data->ay_cms2) % 100),
            (data->az_cms2 < 0) ? "-" : "", (long)(labs(data->az_cms2) / 100), (long)(labs(data->az_cms2) % 100),
            (data->angle_x_ddeg < 0) ? "-" : "", (long)(labs(data->angle_x_ddeg) / 10), (long)(labs(data->angle_x_ddeg) % 10),
            (data->angle_y_ddeg < 0) ? "-" : "", (long)(labs(data->angle_y_ddeg) / 10), (long)(labs(data->angle_y_ddeg) % 10),
            (data->angle_z_ddeg < 0) ? "-" : "", (long)(labs(data->angle_z_ddeg) / 10), (long)(labs(data->angle_z_ddeg) % 10),
            (data->gx_ddeg < 0) ? "-" : "", (long)(labs(data->gx_ddeg) / 10), (long)(labs(data->gx_ddeg) % 10),
            (data->gy_ddeg < 0) ? "-" : "", (long)(labs(data->gy_ddeg) / 10), (long)(labs(data->gy_ddeg) % 10),
            (data->gz_ddeg < 0) ? "-" : "", (long)(labs(data->gz_ddeg) / 10), (long)(labs(data->gz_ddeg) % 10));
    }
}

void print_mcp(int32_t temperature_centi_c){
    printf("MCP9808 Temperature : %s%ld.%02ld deg C\n",
            (temperature_centi_c < 0) ? "-" : "",
            (long)(labs(temperature_centi_c) / 100),
            (long)(labs(temperature_centi_c) % 100));
}

void print_bme(const bme680_protoseed_data_t *data){
    if (data != NULL) {
        printf("BME680 -> Temp: %.2f deg C | Pression: %.2f hPa | Humidite: %.2f %%\n",
                (double)data->temperature_c,
                (double)data->pressure_hpa,
                (double)data->humidity_pct);
    }
}