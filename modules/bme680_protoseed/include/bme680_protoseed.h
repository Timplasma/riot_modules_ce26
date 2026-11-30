#ifndef BME680_PROTOSEED_H
#define BME680_PROTOSEED_H

#include "bme680.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Pression de reference initiale a Plouzane (~80 m d'altitude) en hPa.
 * Pourra etre calculee dynamiquement depuis l'altitude GPS initiale plus tard. */
#ifndef BME680_INIT_REF_PRESS_HPA
#define BME680_INIT_REF_PRESS_HPA   (1003.70f)
#endif

typedef struct {
    float temperature_c;
    float pressure_hpa;
    float humidity_pct;
} bme680_protoseed_data_t;

int bme680_protoseed_init(bme680_t *dev);
int bme680_protoseed_read(bme680_t *dev, bme680_protoseed_data_t *out);
float bme680_protoseed_get_temp_offset(void);
float bme680_protoseed_get_press_scale(void);

#ifdef __cplusplus
}
#endif

#endif /* BME680_PROTOSEED_H */
