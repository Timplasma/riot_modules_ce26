#ifndef BME680_PROTOSEED_H
#define BME680_PROTOSEED_H

#include "bme680.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float temperature_c;
    float pressure_hpa;
    float humidity_pct;
} bme680_protoseed_data_t;

int bme680_protoseed_init(bme680_t *dev);
int bme680_protoseed_read(bme680_t *dev, bme680_protoseed_data_t *out);
float bme680_protoseed_get_temp_offset(void);

#ifdef __cplusplus
}
#endif

#endif /* BME680_PROTOSEED_H */
