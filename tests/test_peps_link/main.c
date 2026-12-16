#include <stdio.h>
#include "ztimer.h"
#include "peps_link.h"

/* The PEPS is on UART 1 (the console stays on UART 0 / ST-Link USB) */
#ifndef PEPS_UART_DEV
#define PEPS_UART_DEV UART_DEV(1)
#endif

int main(void)
{
    ztimer_sleep(ZTIMER_MSEC, 500);
    puts("\n=== TEST INDEPENDANT PEPS_LINK ===");

    if (peps_link_init(PEPS_UART_DEV) != 0) {
        puts("[ERR] Echec initialisation UART PEPS");
        return 1;
    }

    while (1) {
        puts("[TEST] Passivation partielle SOLAR...");
        bool ok_part = peps_passivate_target(PEPS_TARGET_SOLAR);
        printf("[RES] Passivate SOLAR -> %s\n", ok_part ? "OK" : "ERR");

        puts("[TEST] Reset SOLAR...");
        peps_reset_target(PEPS_TARGET_SOLAR);

        peps_telemetry_t tm;
        if (peps_request_telemetry(&tm)) {
            printf("[TM] bat=%ldmV (%ldmA) | sol=%ldmV (%ldmA) | temp=%ld.%02ldC | err=0x%02X\n",
                   (long)tm.battery_bus_mv,
                   (long)tm.battery_current_ma,
                   (long)tm.solar_bus_mv,
                   (long)tm.solar_current_ma,
                   (long)(tm.temperature_centi_c / 100),
                   (long)((tm.temperature_centi_c % 100) < 0 ? -(tm.temperature_centi_c % 100)
                                                             : (tm.temperature_centi_c % 100)),
                   tm.error_mask);
        } else {
            puts("[TM] Aucune telemetrie valide recue");
        }

        puts("[TEST] Passivation complete (ALL)...");
        bool ok_all = peps_passivate_all();
        printf("[RES] Passivate ALL -> %s\n", ok_all ? "OK" : "ERR");

        puts("[TEST] Reset ALL...");
        peps_reset_all();

        ztimer_sleep(ZTIMER_MSEC, 5000);
    }

    return 0;
}
