#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "periph/gpio.h"
#include "periph/uart.h"
#include "tsrb.h"
#include "ztimer.h"

/* UART_DEV(1) correspond a USART1 : D5 (PB6) est la sortie TX,
 * D4 (PB7) est l'entree RX. UART_DEV(0) reste reserve a la console USB. */
#define PEPS_UART_DEV   UART_DEV(1)
#define PEPS_BAUDRATE   115200U
#define RX_BUF_SIZE     128U
#define LED_PIN         GPIO_PIN(PORT_B, 3)

// Zone memoire circulaire servant a conserver les octets recus en asynchrone.
static uint8_t _rx_mem[RX_BUF_SIZE];
static tsrb_t _rx_rb;

// Fonction d'interruption appellee a chaque octet recu sur l'UART.
static void _on_rx(void *arg, uint8_t data)
{
    (void)arg;
    // Le caractere est ajoute au buffer circulaire au lieu d'attendre dans l'ISR. 
    tsrb_add_one(&_rx_rb, data);
}

// Envoie un message suivi d'une fin de ligne au module PEPS.
static void _send_peps_line(const char *msg)
{
    uart_write(PEPS_UART_DEV, (const uint8_t *)msg, strlen(msg));
    uart_write(PEPS_UART_DEV, (const uint8_t *)"\n", 1);
}

int main(void)
{
    // Configure la LED et l'eteint avant le debut du test.
    gpio_init(LED_PIN, GPIO_OUT);
    gpio_clear(LED_PIN);

    // Initialise le buffer circulaire puis le port UART de communication.
    tsrb_init(&_rx_rb, _rx_mem, sizeof(_rx_mem));
    if (uart_init(PEPS_UART_DEV, PEPS_BAUDRATE, _on_rx, NULL) != UART_OK) {
        puts("[ERREUR] Impossible d'initialiser UART_DEV(1) (D5/D4)");
        return 1;
    }

    puts("=== Test Ping/Pong ThingSAT (D5/D4) <-> PEPS (D0/D1) ===");

    // Tampon contenant une ligne complete recue sur l'UART.
    char line[80];

    // Execute le test de communication en continu.
    while (1) {
        // Vide les anciennes donnees avant chaque nouvelle tentative PING.
        tsrb_clear(&_rx_rb);

        puts("[ThingSAT -> PEPS] Envoi : PING_THINGSAT");
        _send_peps_line("PING_THINGSAT");

        // Prepare la reception avec un timeout de 500 ms.
        size_t idx = 0;
        bool got_pong = false;
        uint32_t start = ztimer_now(ZTIMER_MSEC);

        // Attend une reponse pendant 500 ms sans bloquer plus longtemps.
        while ((ztimer_now(ZTIMER_MSEC) - start) < 500U) {
            int c = tsrb_get_one(&_rx_rb);
            if (c < 0) {
                // Pas de caractere disponible : attend brièvement avant de recommencer.
                ztimer_sleep(ZTIMER_MSEC, 2);
                continue;
            }

            // Ignore les retours chariot ; les fins de ligne sont detectees avec '\n'.
            if (c == '\r') {
                continue;
            }
            if (c == '\n') {
                line[idx] = '\0';
                if (idx > 0) {
                    // Une reponse a ete recue : signale-la sur la console et la LED.
                    gpio_toggle(LED_PIN);
                    printf("[ThingSAT <- PEPS] Recu  : %s\n", line);
                    got_pong = true;
                    break;
                }
                idx = 0;
            } else if (idx + 1 < sizeof(line)) {
                // Reconstitue la ligne caractere par caractere.
                line[idx++] = (char)c;
            }
        }

        if (!got_pong) {
            puts("[ThingSAT <- PEPS] Aucune reponse (timeout 500 ms)");
        }

        // Marque une pause d'une seconde avant le prochain PING.
        ztimer_sleep(ZTIMER_MSEC, 1000U);
    }

    return 0;
}
