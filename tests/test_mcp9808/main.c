#include <stdio.h>
#include <stdlib.h>
#include "mcp9808.h"
#include "ztimer.h"

int main(void)
{
    mcp9808_t mcp;
    int32_t temp_centi = 0;

    ztimer_sleep(ZTIMER_MSEC, 500);
    puts("\n=== TEST CAPTEUR TEMPERATURE MCP9808 (0x18) ===");

    if (mcp9808_init(&mcp, I2C_DEV(0), MCP9808_ADDR) == 0) {
        puts("MCP9808 identifie (Manuf=0x0054, Dev=0x0400)");
    } else {
        puts("Erreur init MCP9808 (0x18)");
    }

    while (1) {
        if (mcp9808_read_centi_c(&mcp, &temp_centi) == 0) {
            printf("MCP9808 Temperature : %s%ld.%02ld deg C\n",
                   (temp_centi < 0) ? "-" : "",
                   (long)(labs(temp_centi) / 100),
                   (long)(labs(temp_centi) % 100));
        } else {
            puts("MCP9808 : erreur lecture I2C");
        }
        ztimer_sleep(ZTIMER_MSEC, 1000);
    }

    return 0;
}
