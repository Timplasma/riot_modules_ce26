#include <stdio.h>
#include <string.h>
#include "periph/uart.h"
#include "ztimer.h"

/* UART_DEV(1) = USART1 : D5 (PB6) = TX, D4 (PB7) = RX */
#define RPI_UART_DEV   UART_DEV(1)
#define RPI_BAUDRATE   115200U

int main(void)
{
    if (uart_init(RPI_UART_DEV, RPI_BAUDRATE, NULL, NULL) != UART_OK) {
        puts("Erreur init UART_DEV(1) (D5/D4)");
        return 1;
    }

    puts("=== Envoi ThingSAT -> Raspberry Pi sur D5 (TX) / D4 (RX) ===");

    char msg[64];
    uint32_t count = 1;

    while (1) {
        int len = snprintf(msg, sizeof(msg), "THINGSAT_MOT_%lu\r\n", (unsigned long)count++);
        if (len > 0) {
            uart_write(RPI_UART_DEV, (const uint8_t *)msg, (size_t)len);
            printf("Envoi sur D5 : %s", msg);
        }
        ztimer_sleep(ZTIMER_MSEC, 2000U);
    }

    return 0;
}
