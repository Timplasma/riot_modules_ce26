#include "peps_link.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tsrb.h"
#include "ztimer.h"

/* Paramètres fixes de la liaison série avec le PEPS. */
#define PEPS_BAUDRATE        115200U
#define PEPS_RX_BUF_SIZE     256U
#define PEPS_STEP_DELAY_MS   100U
#define PEPS_RESP_TIMEOUT_MS 200U

/* Périphérique UART actif, mémoire du tampon RX et tampon circulaire associé. */
static uart_t _peps_uart = UART_UNDEF;
static uint8_t _rx_mem[PEPS_RX_BUF_SIZE];
static tsrb_t _rx_rb;

/* Convertit une cible numérique en son nom utilisé dans les commandes PEPS. */
static const char *_target_to_str(peps_target_t target)
{
    switch (target) {
        case PEPS_TARGET_SOLAR:     return "SOLAR";
        case PEPS_TARGET_PAYLOAD:   return "PAYLOAD";
        case PEPS_TARGET_DISCHARGE: return "DISCHARGE";
        default:                    return "UNKNOWN";
    }
}

/* Callback appelé lors de la réception UART : on ajoute chaque octet au tampon circulaire. */
static void _uart_rx_cb(void *arg, uint8_t data)
{
    (void)arg;
    tsrb_add_one(&_rx_rb, data);
}

/* Supprime toute donnée reçue précédemment mais non encore lue. */
static void _flush_rx(void)
{
    tsrb_clear(&_rx_rb);
}

/* Lit jusqu'à la fin de ligne ou jusqu'à l'expiration du délai ; retourne -1 sans donnée. */
static int _read_line(char *buf, size_t max_len, uint32_t timeout_ms)
{
    size_t idx = 0;
    uint32_t start = ztimer_now(ZTIMER_MSEC);

    while ((ztimer_now(ZTIMER_MSEC) - start) < timeout_ms) {
        int c = tsrb_get_one(&_rx_rb);
        if (c < 0) {
            /* Aucun octet disponible : attend brièvement avant une nouvelle lecture. */
            ztimer_sleep(ZTIMER_MSEC, 2);
            continue;
        }
        /* Le PEPS peut terminer les lignes avec CRLF ; seul '\n' marque la fin. */
        if (c == '\r') {
            continue;
        }
        if (c == '\n') {
            buf[idx] = '\0';
            return (int)idx;
        }
        /* Conserve un octet libre pour le caractère de fin de chaîne. */
        if (idx + 1 < max_len) {
            buf[idx++] = (char)c;
        }
    }
    buf[idx] = '\0';
    return (idx > 0) ? (int)idx : -1;
}

/* Initialise l'UART PEPS et vide les éventuels octets présents au démarrage. */
int peps_link_init(uart_t uart_dev)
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

/* Envoie une commande sans contrôle de protocole, suivie d'une fin de ligne. */
void peps_send_raw(const char *cmd)
{
    if (_peps_uart == UART_UNDEF || cmd == NULL) {
        return;
    }
    uart_write(_peps_uart, (const uint8_t *)cmd, strlen(cmd));
    uart_write(_peps_uart, (const uint8_t *)"\n", 1);
}

/* Réalise la séquence ARM/CONFIRM/EXECUTE pour une seule cible. */
bool peps_passivate_target(peps_target_t target)
{
    const char *steps[3] = { "ARM", "CONFIRM", "EXECUTE" };
    const char *t_str = _target_to_str(target);
    char cmd[32];
    char resp[64];

    for (size_t i = 0; i < 3; i++) {
        /* Ignore les réponses provenant de l'étape précédente. */
        _flush_rx();
        snprintf(cmd, sizeof(cmd), "%s %s", steps[i], t_str);
        peps_send_raw(cmd);

        if (_read_line(resp, sizeof(resp), PEPS_RESP_TIMEOUT_MS) > 0) {
            /* Toute réponse commençant par ERR fait échouer la passivation. */
            if (strncmp(resp, "ERR", 3) == 0) {
                return false;
            }
        }
        ztimer_sleep(ZTIMER_MSEC, PEPS_STEP_DELAY_MS);
    }
    return true;
}

/* Passe les trois charges à l'état passivé, puis demande l'état général. */
bool peps_passivate_all(void)
{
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

/* Réinitialise une cible donnée. */
void peps_reset_target(peps_target_t target)
{
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "RESET %s", _target_to_str(target));
    peps_send_raw(cmd);
    /* Laisse au PEPS le temps de traiter la commande avant une prochaine action. */
    ztimer_sleep(ZTIMER_MSEC, PEPS_STEP_DELAY_MS);
}

/* Réinitialise les trois cibles dans l'ordre discharge, payload, solar. */
void peps_reset_all(void)
{
    peps_reset_target(PEPS_TARGET_DISCHARGE);
    peps_reset_target(PEPS_TARGET_PAYLOAD);
    peps_reset_target(PEPS_TARGET_SOLAR);
}

/* Demande un statut PEPS ; la réponse reste disponible dans le tampon RX. */
void peps_request_status(void)
{
    _flush_rx();
    peps_send_raw("STATUS");
}

/* Extrait un entier suivant une clé présente dans une ligne de réponse. */
static int32_t _extract_i32(const char *line, const char *key)
{
    const char *p = strstr(line, key);
    if (!p) {
        return 0;
    }
    return (int32_t)strtol(p + strlen(key), NULL, 10);
}

/* Demande et décode jusqu'à quatre lignes de télémétrie PEPS. */
bool peps_request_telemetry(peps_telemetry_t *out_tm)
{
    if (!out_tm) {
        return false;
    }
    /* Remet la structure à zéro afin qu'elle ne conserve aucune valeur ancienne. */
    memset(out_tm, 0, sizeof(*out_tm));

    _flush_rx();
    peps_send_raw("TELEMETRY");

    char line[96];
    for (int i = 0; i < 4; i++) {
        if (_read_line(line, sizeof(line), PEPS_RESP_TIMEOUT_MS) <= 0) {
            break;
        }
        /* Ligne batterie : tension du bus et courant de charge/décharge. */
        if (strncmp(line, "TM BATTERY", 10) == 0) {
            out_tm->battery_bus_mv = _extract_i32(line, "BUS_MV=");
            out_tm->battery_current_ma = _extract_i32(line, "CURRENT_MA=");
            out_tm->valid = true;
        }
        /* Ligne solaire : tension et courant des panneaux. */
        else if (strncmp(line, "TM SOLAR", 8) == 0) {
            out_tm->solar_bus_mv = _extract_i32(line, "BUS_MV=");
            out_tm->solar_current_ma = _extract_i32(line, "CURRENT_MA=");
        }
        /* Ligne température : convertit le format °C décimal en centièmes de degré. */
        else if (strncmp(line, "TM TEMPERATURE", 14) == 0) {
            const char *p = strstr(line, "C=");
            if (p) {
                char *endptr = NULL;
                long deg = strtol(p + 2, &endptr, 10);
                long centi = (endptr && *endptr == '.') ? strtol(endptr + 1, NULL, 10) : 0;
                out_tm->temperature_centi_c = (int32_t)(deg * 100 + (deg < 0 ? -centi : centi));
            }
        }
        /* Ligne d'état : masque des erreurs codé sur un octet. */
        else if (strncmp(line, "TM STATE", 8) == 0) {
            out_tm->error_mask = (uint8_t)_extract_i32(line, "ERROR_MASK=");
        }
    }
    return out_tm->valid;
}
