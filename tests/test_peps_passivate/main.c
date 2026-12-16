#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "periph/gpio.h"
#include "periph/uart.h"
#include "tsrb.h"
#include "ztimer.h"

/* UART_DEV(1) = USART1 : D5 (PB6) = TX, D4 (PB7) = RX */
/* UART_DEV(0) reste dedie a la console USB PC (printf / tio) */
#define PEPS_UART_DEV       UART_DEV(1)
#define PEPS_BAUDRATE       115200U
#define PEPS_STEP_DELAY_MS  100U
#define RX_BUF_SIZE         256U
#define LED_PIN             GPIO_PIN(PORT_B, 3)

/* Relais teste : "SOLAR" (K2), "PAYLOAD" (K1) ou "DISCHARGE" (K3) */
#define TEST_TARGET         "SOLAR"

static uint8_t _rx_mem[RX_BUF_SIZE];
static tsrb_t _rx_rb;

static void _on_rx(void *arg, uint8_t data)
{
    (void)arg;
    tsrb_add_one(&_rx_rb, data);
}

static void _send_cmd(const char *cmd)
{
    printf("[ThingSAT -> PEPS] > %s\n", cmd);
    uart_write(PEPS_UART_DEV, (const uint8_t *)cmd, strlen(cmd));
    uart_write(PEPS_UART_DEV, (const uint8_t *)"\n", 1);
}

/* Lit et affiche toutes les lignes renvoyees par le PEPS pendant timeout_ms */
static bool _read_and_print_responses(uint32_t timeout_ms, bool *saw_err)
{
    char line[96];
    size_t idx = 0;
    bool got_any = false;
    uint32_t start = ztimer_now(ZTIMER_MSEC);

    if (saw_err) {
        *saw_err = false;
    }

    while ((ztimer_now(ZTIMER_MSEC) - start) < timeout_ms) {
        int c = tsrb_get_one(&_rx_rb);
        if (c < 0) {
            ztimer_sleep(ZTIMER_MSEC, 2);
            continue;
        }
        if (c == '\r') {
            continue;
        }
        if (c == '\n') {
            line[idx] = '\0';
            if (idx > 0) {
                got_any = true;
                printf("[PEPS -> ThingSAT] < %s\n", line);
                if (saw_err && strncmp(line, "ERR", 3) == 0) {
                    *saw_err = true;
                }
            }
            idx = 0;
        } else if (idx + 1 < sizeof(line)) {
            line[idx++] = (char)c;
        }
    }
    return got_any;
}

static bool _passivate_target(const char *target)
{
    const char *steps[3] = { "ARM", "CONFIRM", "EXECUTE" };
    char cmd[32];

    for (size_t i = 0; i < 3; i++) {
        bool err = false;
        tsrb_clear(&_rx_rb);
        snprintf(cmd, sizeof(cmd), "%s %s", steps[i], target);
        _send_cmd(cmd);
        _read_and_print_responses(250U, &err);
        if (err) {
            printf("[ERREUR] Sequence interrompue sur %s\n", cmd);
            return false;
        }
        ztimer_sleep(ZTIMER_MSEC, PEPS_STEP_DELAY_MS);
    }
    return true;
}

int main(void)
{
    gpio_init(LED_PIN, GPIO_OUT);
    gpio_clear(LED_PIN);

    tsrb_init(&_rx_rb, _rx_mem, sizeof(_rx_mem));
    if (uart_init(PEPS_UART_DEV, PEPS_BAUDRATE, _on_rx, NULL) != UART_OK) {
        puts("[ERREUR] Impossible d'initialiser UART_DEV(1) (D5/D4)");
        return 1;
    }

    ztimer_sleep(ZTIMER_MSEC, 1500U);
    puts("\n=== Test Passivation Relais + STATUS (ThingSAT <-> PEPS) ===");

    while (1) {
        puts("\n--- 1. Verification STATUS initial ---");
        tsrb_clear(&_rx_rb);
        _send_cmd("STATUS");
        if (!_read_and_print_responses(350U, NULL)) {
            puts("[WARN] Aucune reponse au STATUS initial");
        }

        printf("\n--- 2. Envoi ordre de passivation sur %s ---\n", TEST_TARGET);
        if (_passivate_target(TEST_TARGET)) {
            gpio_set(LED_PIN);
            puts("[INFO] Sequence ARM -> CONFIRM -> EXECUTE terminee.");
        }

        puts("\n--- 3. Verification STATUS apres passivation ---");
        tsrb_clear(&_rx_rb);
        _send_cmd("STATUS");
        _read_and_print_responses(350U, NULL);

        /* Maintien 4 secondes pour observer le relais bascule et LD2 allumee */
        ztimer_sleep(ZTIMER_MSEC, 4000U);

        printf("\n--- 4. Remise a zero (RESET %s) + STATUS ---\n", TEST_TARGET);
        tsrb_clear(&_rx_rb);
        _send_cmd("RESET " TEST_TARGET);
        _read_and_print_responses(250U, NULL);
        ztimer_sleep(ZTIMER_MSEC, PEPS_STEP_DELAY_MS);

        tsrb_clear(&_rx_rb);
        _send_cmd("STATUS");
        _read_and_print_responses(350U, NULL);
        gpio_clear(LED_PIN);

        puts("\n=== Fin du cycle (prochain test dans 10 s) ===");
        ztimer_sleep(ZTIMER_MSEC, 10000U);
    }

    return 0;
}
