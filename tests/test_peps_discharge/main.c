#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "periph/gpio.h"
#include "periph/uart.h"
#include "tsrb.h"
#include "ztimer.h"

/* UART_DEV(1) = USART1 : D5 (PB6) = TX, D4 (PB7) = RX */
/* UART_DEV(0) reste dedie a la console USB PC (printf / tio) */
#define PEPS_UART_DEV           UART_DEV(1)
#define PEPS_BAUDRATE           115200U
#define PEPS_STARTUP_DELAY_SEC  10U
#define PEPS_STEP_DELAY_MS      100U
#define RX_BUF_SIZE             256U
#define LED_PIN                 GPIO_PIN(PORT_B, 3)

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

/* Lit les lignes renvoyees par le PEPS et verifie la presence d'une chaine attendue */
static bool _read_responses(uint32_t timeout_ms, const char *expected, bool *saw_err)
{
    char line[96];
    size_t idx = 0;
    bool got_any = false;
    bool matched = (expected == NULL);
    uint32_t start = ztimer_now(ZTIMER_MSEC);
    uint32_t last_rx = start;

    if (saw_err) {
        *saw_err = false;
    }

    while ((ztimer_now(ZTIMER_MSEC) - start) < timeout_ms) {
        int c = tsrb_get_one(&_rx_rb);
        if (c < 0) {
            if (got_any && (ztimer_now(ZTIMER_MSEC) - last_rx) >= 40U) {
                break;
            }
            ztimer_sleep(ZTIMER_MSEC, 2);
            continue;
        }

        last_rx = ztimer_now(ZTIMER_MSEC);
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
                if (expected && strstr(line, expected) != NULL) {
                    matched = true;
                }
            }
            idx = 0;
        } else if (idx + 1 < sizeof(line)) {
            line[idx++] = (char)c;
        }
    }

    return got_any && matched;
}

static bool _passivate_discharge(void)
{
    const char *cmds[3] = {
        "ARM DISCHARGE",
        "CONFIRM DISCHARGE",
        "EXECUTE DISCHARGE"
    };

    for (size_t i = 0; i < 3; i++) {
        bool err = false;
        tsrb_clear(&_rx_rb);
        _send_cmd(cmds[i]);
        if (!_read_responses(300U, "OK", &err) || err) {
            printf("[ERREUR] Echec sur la commande : %s\n", cmds[i]);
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

    puts("\n=== Test Passivation Relais DISCHARGE (K3) ===");
    printf("Attente de %u secondes apres branchement avant envoi des commandes...\n",
           (unsigned)PEPS_STARTUP_DELAY_SEC);

    for (uint8_t sec = PEPS_STARTUP_DELAY_SEC; sec > 0; sec--) {
        printf("  Lancement dans %u s...\n", (unsigned)sec);
        gpio_toggle(LED_PIN);
        ztimer_sleep(ZTIMER_MSEC, 1000U);
    }
    gpio_clear(LED_PIN);

    /* 1. Controle STATUS initial */
    puts("\n--- 1. Verification STATUS initial ---");
    tsrb_clear(&_rx_rb);
    _send_cmd("STATUS");
    if (!_read_responses(350U, "STATE DISCHARGE NORMAL", NULL)) {
        puts("[WARN] DISCHARGE n'est pas en etat NORMAL au depart (ou PEPS muet)");
    }

    /* 2. Sequence ARM -> CONFIRM -> EXECUTE sur DISCHARGE */
    puts("\n--- 2. Passivation DISCHARGE (ARM -> CONFIRM -> EXECUTE) ---");
    if (!_passivate_discharge()) {
        puts("[ECHEC] Sequence de passivation DISCHARGE interrompue.");
        return 1;
    }
    gpio_set(LED_PIN);

    /* 3. Verification STATUS apres passivation */
    puts("\n--- 3. Verification STATUS apres passivation ---");
    tsrb_clear(&_rx_rb);
    _send_cmd("STATUS");
    if (_read_responses(350U, "STATE DISCHARGE PASSIVATED", NULL)) {
        puts("[SUCCES] Relais DISCHARGE (K3) confirme PASSIVATED !");
    } else {
        puts("[ECHEC] STATUS ne confirme pas STATE DISCHARGE PASSIVATED !");
    }

    /* Maintien 4 s pour observer le relais K3 bascule et LD2 allumee sur le PEPS */
    ztimer_sleep(ZTIMER_MSEC, 4000U);

    /* 4. Remise a zero du relais bistable DISCHARGE (dev uniquement) */
    puts("\n--- 4. Remise a zero (RESET DISCHARGE) + STATUS ---");
    tsrb_clear(&_rx_rb);
    _send_cmd("RESET DISCHARGE");
    _read_responses(300U, "OK", NULL);
    ztimer_sleep(ZTIMER_MSEC, PEPS_STEP_DELAY_MS);

    tsrb_clear(&_rx_rb);
    _send_cmd("STATUS");
    if (_read_responses(350U, "STATE DISCHARGE NORMAL", NULL)) {
        puts("[SUCCES] Relais DISCHARGE (K3) revenu en etat NORMAL.");
    }
    gpio_clear(LED_PIN);

    puts("\n=== Fin du test DISCHARGE (appuie sur RESET sur la ThingSAT pour relancer) ===");

    while (1) {
        ztimer_sleep(ZTIMER_MSEC, 1000U);
    }

    return 0;
}
