#ifndef PEPS_LINK_H
#define PEPS_LINK_H

#include <stdbool.h>
#include <stdint.h>
#include "periph/uart.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Charges pouvant être pilotées via le PEPS. */
typedef enum {
    PEPS_TARGET_SOLAR = 0,
    PEPS_TARGET_PAYLOAD = 1,
    PEPS_TARGET_DISCHARGE = 2
} peps_target_t;

/* Dernières valeurs de télémétrie reçues depuis le PEPS.
 * Les tensions sont exprimées en millivolts, les courants en milliampères
 * et la température en centièmes de degré Celsius. */
typedef struct {
    int32_t battery_bus_mv;
    int32_t battery_current_ma;
    int32_t solar_bus_mv;
    int32_t solar_current_ma;
    int32_t temperature_centi_c;
    uint8_t error_mask;
    bool valid; /* Indique qu'au moins une télémétrie batterie valide a été reçue. */
} peps_telemetry_t;

/* Initialise la liaison UART avec le PEPS. Retourne 0 en cas de succès, -1 sinon. */
int peps_link_init(uart_t uart_dev);

/* Envoie une commande brute au PEPS, sans attendre de réponse. */
void peps_send_raw(const char *cmd);

/* Lance la séquence ARM/CONFIRM/EXECUTE pour une cible donnée. */
bool peps_passivate_target(peps_target_t target);

/* Passe successivement les charges solaire, payload et discharge à l'état passivé.
 * Retourne false dès qu'une étape échoue. */
bool peps_passivate_all(void);

/* Réinitialise une cible donnée. */
void peps_reset_target(peps_target_t target);

/* Réinitialise toutes les cibles. */
void peps_reset_all(void);

/* Demande au PEPS son statut. La réponse est traitée directement dans l'UART RX. */
void peps_request_status(void);

/* Demande la télémétrie et remplit out_tm.
 * Retourne true si au moins une donnée batterie valide a été reçue. */
bool peps_request_telemetry(peps_telemetry_t *out_tm);

#ifdef __cplusplus
}
#endif

#endif /* PEPS_LINK_H */
