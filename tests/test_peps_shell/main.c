#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "periph/uart.h"
#include "shell.h"
#include "tsrb.h"
#include "ztimer.h"

/* UART_DEV(0) = console USB WSL | UART_DEV(1) = liaison PEPS (D5 TX / D4 RX) */
#define PEPS_UART_DEV         UART_DEV(1)
#define PEPS_BAUDRATE         115200U
#define PEPS_RX_BUF_SIZE      512U
#define PEPS_STEP_DELAY_MS    100U
#define PEPS_RESP_TIMEOUT_MS  250U

typedef enum {
    PEPS_TARGET_SOLAR = 0,
    PEPS_TARGET_PAYLOAD = 1,
    PEPS_TARGET_DISCHARGE = 2
} peps_target_t;

typedef struct {
    int32_t battery_bus_mv;
    int32_t battery_current_ma;
    int32_t solar_bus_mv;
    int32_t solar_current_ma;
    int32_t temperature_centi_c;
    uint8_t error_mask;
    bool valid;
} peps_telemetry_t;

static uart_t _peps_uart = UART_UNDEF;
static uint8_t _rx_mem[PEPS_RX_BUF_SIZE];
static tsrb_t _rx_rb;

/* --- Utilitaires internes --- */

static bool _eq_nocase(const char *a, const char *b)
{
    while (*a && *b) {
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b)) {
            return false;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

static const char *_target_to_str(peps_target_t target)
{
    switch (target) {
        case PEPS_TARGET_SOLAR:     return "SOLAR";
        case PEPS_TARGET_PAYLOAD:   return "PAYLOAD";
        case PEPS_TARGET_DISCHARGE: return "DISCHARGE";
        default:                    return "UNKNOWN";
    }
}

static bool _parse_target(const char *arg, peps_target_t *out_target)
{
    if (_eq_nocase(arg, "solar")) {
        *out_target = PEPS_TARGET_SOLAR;
        return true;
    }
    if (_eq_nocase(arg, "payload")) {
        *out_target = PEPS_TARGET_PAYLOAD;
        return true;
    }
    if (_eq_nocase(arg, "discharge")) {
        *out_target = PEPS_TARGET_DISCHARGE;
        return true;
    }
    return false;
}

static void _uart_rx_cb(void *arg, uint8_t data)
{
    (void)arg;
    tsrb_add_one(&_rx_rb, data);
}

static void _flush_rx(void)
{
    tsrb_clear(&_rx_rb);
}

static int _read_line(char *buf, size_t max_len, uint32_t timeout_ms)
{
    size_t idx = 0;
    uint32_t start = ztimer_now(ZTIMER_MSEC);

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
            buf[idx] = '\0';
            return (int)idx;
        }
        if (idx + 1 < max_len) {
            buf[idx++] = (char)c;
        }
    }
    buf[idx] = '\0';
    return (idx > 0) ? (int)idx : -1;
}

static int32_t _extract_i32(const char *line, const char *key)
{
    const char *p = strstr(line, key);
    if (!p) {
        return 0;
    }
    return (int32_t)strtol(p + strlen(key), NULL, 10);
}

/* --- Fonctions PEPS (identiques au pilote peps_link) --- */

static int peps_link_init(uart_t uart_dev)
{
    _peps_uart = uart_dev;
    tsrb_init(&_rx_rb, _rx_mem, sizeof(_rx_mem));

    if (uart_init(_peps_uart, PEPS_BAUDRATE, _uart_rx_cb, NULL) != UART_OK) {
        return -1;
    }

    ztimer_sleep(ZTIMER_MSEC, 100);
    _flush_rx();
    return 0;
}

static void peps_send_raw(const char *cmd)
{
    if (_peps_uart == UART_UNDEF || cmd == NULL) {
        return;
    }
    printf("[TX -> PEPS] %s\n", cmd);
    uart_write(_peps_uart, (const uint8_t *)cmd, strlen(cmd));
    uart_write(_peps_uart, (const uint8_t *)"\n", 1);
}

static int _drain_and_print(int max_lines, uint32_t timeout_ms)
{
    char resp[128];
    int count = 0;

    for (int i = 0; i < max_lines; i++) {
        int len = _read_line(resp, sizeof(resp), (i == 0) ? timeout_ms : 80U);
        if (len <= 0) {
            break;
        }
        printf("[RX <- PEPS] %s\n", resp);
        count++;
    }
    if (count == 0) {
        puts("[RX <- PEPS] (aucune reponse - timeout)");
    }
    return count;
}

static void peps_request_status(void)
{
    _flush_rx();
    peps_send_raw("STATUS");
    _drain_and_print(4, PEPS_RESP_TIMEOUT_MS);
}

static bool peps_passivate_target(peps_target_t target)
{
    const char *steps[3] = { "ARM", "CONFIRM", "EXECUTE" };
    const char *t_str = _target_to_str(target);
    char cmd[32];
    char resp[96];

    for (size_t i = 0; i < 3; i++) {
        _flush_rx();
        snprintf(cmd, sizeof(cmd), "%s %s", steps[i], t_str);
        peps_send_raw(cmd);

        if (_read_line(resp, sizeof(resp), PEPS_RESP_TIMEOUT_MS) > 0) {
            printf("[RX <- PEPS] %s\n", resp);
            if (strncmp(resp, "ERR", 3) == 0) {
                printf("[ERREUR] Sequence %s interrompue sur %s\n", t_str, steps[i]);
                return false;
            }
        } else {
            printf("[WARN] Pas de reponse sur %s\n", cmd);
        }
        ztimer_sleep(ZTIMER_MSEC, PEPS_STEP_DELAY_MS);
    }
    return true;
}

static bool peps_passivate_all(void)
{
    puts("=== PASSIVATION COMPLETE (SOLAR -> PAYLOAD -> DISCHARGE) ===");
    if (!peps_passivate_target(PEPS_TARGET_SOLAR)) {
        return false;
    }
    if (!peps_passivate_target(PEPS_TARGET_PAYLOAD)) {
        return false;
    }
    if (!peps_passivate_target(PEPS_TARGET_DISCHARGE)) {
        return false;
    }
    peps_request_status();
    return true;
}

static void peps_reset_target(peps_target_t target)
{
    char cmd[32];
    _flush_rx();
    snprintf(cmd, sizeof(cmd), "RESET %s", _target_to_str(target));
    peps_send_raw(cmd);
    _drain_and_print(2, PEPS_RESP_TIMEOUT_MS);
    ztimer_sleep(ZTIMER_MSEC, PEPS_STEP_DELAY_MS);
}

static void peps_reset_all(void)
{
    puts("=== RESET COMPLET (DISCHARGE -> PAYLOAD -> SOLAR) ===");
    peps_reset_target(PEPS_TARGET_DISCHARGE);
    peps_reset_target(PEPS_TARGET_PAYLOAD);
    peps_reset_target(PEPS_TARGET_SOLAR);
    peps_request_status();
}

static bool peps_request_telemetry(peps_telemetry_t *out_tm)
{
    if (!out_tm) {
        return false;
    }
    memset(out_tm, 0, sizeof(*out_tm));

    _flush_rx();
    peps_send_raw("TELEMETRY");

    char line[128];
    for (int i = 0; i < 4; i++) {
        if (_read_line(line, sizeof(line), (i == 0) ? PEPS_RESP_TIMEOUT_MS : 100U) <= 0) {
            break;
        }
        printf("[RX <- PEPS] %s\n", line);

        if (strncmp(line, "TM BATTERY", 10) == 0) {
            out_tm->battery_bus_mv = _extract_i32(line, "BUS_MV=");
            out_tm->battery_current_ma = _extract_i32(line, "CURRENT_MA=");
            out_tm->valid = true;
        }
        else if (strncmp(line, "TM SOLAR", 8) == 0) {
            out_tm->solar_bus_mv = _extract_i32(line, "BUS_MV=");
            out_tm->solar_current_ma = _extract_i32(line, "CURRENT_MA=");
        }
        else if (strncmp(line, "TM TEMPERATURE", 14) == 0) {
            const char *p = strstr(line, "C=");
            if (p) {
                char *endptr = NULL;
                long deg = strtol(p + 2, &endptr, 10);
                long centi = (endptr && *endptr == '.') ? strtol(endptr + 1, NULL, 10) : 0;
                out_tm->temperature_centi_c = (int32_t)(deg * 100 + (deg < 0 ? -centi : centi));
            }
        }
        else if (strncmp(line, "TM STATE", 8) == 0) {
            out_tm->error_mask = (uint8_t)_extract_i32(line, "ERROR_MASK=");
        }
    }
    return out_tm->valid;
}

/* --- Commandes du Shell WSL --- */

static int _cmd_status(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    peps_request_status();
    return 0;
}

static int _cmd_tm(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    peps_telemetry_t tm;
    if (peps_request_telemetry(&tm)) {
        long t_abs = (tm.temperature_centi_c < 0) ? -(tm.temperature_centi_c % 100)
                                                  : (tm.temperature_centi_c % 100);
        printf("[DECODE TM] Batterie: %ld mV (%ld mA) | Solaire: %ld mV (%ld mA) | Temp: %ld.%02ld C | Err: 0x%02X\n",
               (long)tm.battery_bus_mv,
               (long)tm.battery_current_ma,
               (long)tm.solar_bus_mv,
               (long)tm.solar_current_ma,
               (long)(tm.temperature_centi_c / 100),
               t_abs,
               tm.error_mask);
    } else {
        puts("[DECODE TM] Aucune trame TM BATTERY valide recue.");
    }
    return 0;
}

static int _cmd_passivate(int argc, char **argv)
{
    if (argc != 2) {
        puts("Usage: passivate <solar|payload|discharge|all>");
        return 1;
    }
    if (_eq_nocase(argv[1], "all")) {
        bool ok = peps_passivate_all();
        printf("[RESULTAT] Passivation ALL -> %s\n", ok ? "SUCCES" : "ECHEC");
        return ok ? 0 : 1;
    }

    peps_target_t target;
    if (!_parse_target(argv[1], &target)) {
        puts("Cible invalide. Choix: solar, payload, discharge, all");
        return 1;
    }

    bool ok = peps_passivate_target(target);
    printf("[RESULTAT] Passivation %s -> %s\n", _target_to_str(target), ok ? "SUCCES" : "ECHEC");
    return ok ? 0 : 1;
}

static int _cmd_reset(int argc, char **argv)
{
    if (argc != 2) {
        puts("Usage: reset <solar|payload|discharge|all>");
        return 1;
    }
    if (_eq_nocase(argv[1], "all")) {
        peps_reset_all();
        return 0;
    }

    peps_target_t target;
    if (!_parse_target(argv[1], &target)) {
        puts("Cible invalide. Choix: solar, payload, discharge, all");
        return 1;
    }

    peps_reset_target(target);
    return 0;
}

static int _send_single_step(const char *step, int argc, char **argv)
{
    if (argc != 2) {
        printf("Usage: %s <solar|payload|discharge>\n", step);
        return 1;
    }
    peps_target_t target;
    if (!_parse_target(argv[1], &target)) {
        puts("Cible invalide. Choix: solar, payload, discharge");
        return 1;
    }
    char cmd[32];
    _flush_rx();
    snprintf(cmd, sizeof(cmd), "%s %s", step, _target_to_str(target));
    peps_send_raw(cmd);
    _drain_and_print(2, PEPS_RESP_TIMEOUT_MS);
    return 0;
}

static int _cmd_arm(int argc, char **argv)     { return _send_single_step("ARM", argc, argv); }
static int _cmd_confirm(int argc, char **argv) { return _send_single_step("CONFIRM", argc, argv); }
static int _cmd_execute(int argc, char **argv) { return _send_single_step("EXECUTE", argc, argv); }

static int _cmd_raw(int argc, char **argv)
{
    if (argc < 2) {
        puts("Usage: raw <COMMANDE_ASCII> (ex: raw STATUS)");
        return 1;
    }
    char cmd[96] = { 0 };
    size_t pos = 0;
    for (int i = 1; i < argc && pos + 2 < sizeof(cmd); i++) {
        if (i > 1) {
            cmd[pos++] = ' ';
        }
        size_t len = strlen(argv[i]);
        if (pos + len >= sizeof(cmd)) {
            len = sizeof(cmd) - pos - 1;
        }
        memcpy(cmd + pos, argv[i], len);
        pos += len;
    }
    cmd[pos] = '\0';

    _flush_rx();
    peps_send_raw(cmd);
    _drain_and_print(4, PEPS_RESP_TIMEOUT_MS);
    return 0;
}

static const shell_command_t shell_commands[] = {
    { "status",    "Lire l'etat logique des 3 relais (STATUS)",             _cmd_status },
    { "tm",        "Lire et decoder la telemetrie PEPS (TELEMETRY)",        _cmd_tm },
    { "telemetry", "Alias de tm",                                           _cmd_tm },
    { "passivate", "Passivation partielle/totale: passivate <cible|all>",   _cmd_passivate },
    { "reset",     "Reset relais partiel/total: reset <cible|all>",         _cmd_reset },
    { "arm",       "Etape 1 manuelle: arm <solar|payload|discharge>",       _cmd_arm },
    { "confirm",   "Etape 2 manuelle: confirm <solar|payload|discharge>",   _cmd_confirm },
    { "execute",   "Etape 3 manuelle: execute <solar|payload|discharge>",   _cmd_execute },
    { "raw",       "Envoyer une commande ASCII brute au PEPS",              _cmd_raw },
    { NULL, NULL, NULL }
};

int main(void)
{
    ztimer_sleep(ZTIMER_MSEC, 300);
    puts("\n==========================================");
    puts("  CONSOLE TEST PEPS (ThingSAT -> PEPS)");
    puts("  Tapez 'help' pour voir les commandes");
    puts("==========================================");

    if (peps_link_init(PEPS_UART_DEV) != 0) {
        puts("[ERREUR] Impossible d'initialiser UART_DEV(1) (D5/D4)");
        return 1;
    }

    char line_buf[SHELL_DEFAULT_BUFSIZE];
    shell_run(shell_commands, line_buf, SHELL_DEFAULT_BUFSIZE);

    return 0;
}
