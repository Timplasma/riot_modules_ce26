#include <stdio.h>
#include "bme680_protoseed.h"
#include "ztimer.h"

int main(void)
{
    // Instanciation du capteur BME680
    bme680_t dev;
    bme680_protoseed_data_t meas;

    // Attente courte au demarrage pour stabiliser le systeme avant l'initialisation.
    ztimer_sleep(ZTIMER_MSEC, 500);
    puts("\n=== TEST MODULE BME680_PROTOSEED (CALIBRATION INITIALE SOL) ===");

    // Initialise le bus I2C, le BME680 et les coefficients de calibration.
    if (bme680_protoseed_init(&dev) != BME680_OK) {
        puts("Erreur initialisation BME680 (0x76)");
        return 1;
    }

    // Affiche le decalage thermique, la pression de reference et le facteur de pression.
    printf("Calib T (via MCP9808) : %+.2f deg C | Calib P (ref %.2f hPa) : / %.4f\n",
           (double)bme680_protoseed_get_temp_offset(),
           (double)BME680_INIT_REF_PRESS_HPA,
           (double)bme680_protoseed_get_press_scale());

    // Boucle perpetuelle : acquisition puis affichage des mesures toutes les secondes.
    while (1) {
        // Declenche une mesure, attend sa conversion et recupere les donnees corrigees.
        if (bme680_protoseed_read(&dev, &meas) == 0) {
            printf("BME680 -> Temp: %.2f deg C | Pression: %.2f hPa | Humidite: %.2f %%\n",
                   (double)meas.temperature_c,
                   (double)meas.pressure_hpa,
                   (double)meas.humidity_pct);
        } else {
            puts("BME680 : erreur lecture");
        }

        // Attend une seconde avant la prochaine mesure.
        ztimer_sleep(ZTIMER_MSEC, 1000);
    }

    return 0;
}
