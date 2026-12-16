#include <stdio.h>
#include <stdlib.h>
#include "mcp9808.h"
#include "ztimer.h"

int main(void)
{
    // Instance du capteur MCP9808.
    mcp9808_t mcp;

    // Température en centièmes de degré Celsius.
    int32_t temp_centi = 0;

    // Attend 500 ms pour laisser le capteur démarrer.
    ztimer_sleep(ZTIMER_MSEC, 500);
    puts("\n=== TEST CAPTEUR TEMPERATURE MCP9808 (0x18) ===");

    // Initialise le MCP9808 sur le bus I2C 0 à l'adresse 0x18.
    if (mcp9808_init(&mcp, I2C_DEV(0), MCP9808_ADDR) == 0) {
        puts("MCP9808 identifie (Manuf=0x0054, Dev=0x0400)");
    } else {
        puts("Erreur init MCP9808 (0x18)");
    }

    // Boucle permanente : lit puis affiche la température en continu.
    while (1) {
        // Lit la température en centièmes de degré Celsius.
        if (mcp9808_read_centi_c(&mcp, &temp_centi) == 0) {
            /*
            Divise la valeur entière par 100 pour afficher les degrés,
            puis utilise le reste pour afficher les deux décimales.
            */
            printf("MCP9808 Temperature : %s%ld.%02ld deg C\n",
                   (temp_centi < 0) ? "-" : "",
                   (long)(labs(temp_centi) / 100),
                   (long)(labs(temp_centi) % 100));
        } else {
            puts("MCP9808 : erreur lecture I2C");
        }

        // Attend une seconde avant la prochaine lecture.
        ztimer_sleep(ZTIMER_MSEC, 1000);
    }
    return 0;
}
