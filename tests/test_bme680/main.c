#include <stdio.h>
#include "bme680_protoseed.h"
#include "ztimer.h"

int main(void)
{
    bme680_t dev;
    bme680_protoseed_data_t meas;

    ztimer_sleep(ZTIMER_MSEC, 500);
    puts("\n=== TEST MODULE BME680_PROTOSEED (CALIBRATION INITIALE SOL) ===");

    if (bme680_protoseed_init(&dev) != BME680_OK) {
        puts("Erreur initialisation BME680 (0x76)");
        return 1;
    }
    printf("Calib T (via MCP9808) : %+.2f deg C | Calib P (ref %.2f hPa) : / %.4f\n",
           (double)bme680_protoseed_get_temp_offset(),
           (double)BME680_INIT_REF_PRESS_HPA,
           (double)bme680_protoseed_get_press_scale());

    while (1) {
        if (bme680_protoseed_read(&dev, &meas) == 0) {
            printf("BME680 -> Temp: %.2f deg C | Pression: %.2f hPa | Humidite: %.2f %%\n",
                   (double)meas.temperature_c,
                   (double)meas.pressure_hpa,
                   (double)meas.humidity_pct);
        } else {
            puts("BME680 : erreur lecture");
        }
        ztimer_sleep(ZTIMER_MSEC, 1000);
    }

    return 0;
}
