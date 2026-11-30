#include "bme680_protoseed.h"
#include "bme680_params.h"
#include "mcp9808.h"
#include "ztimer.h"

static float s_temp_offset_c   = 0.0f;
static float s_press_scale_div = 1.0f;

float bme680_protoseed_get_temp_offset(void)
{
    return s_temp_offset_c;
}

float bme680_protoseed_get_press_scale(void)
{
    return s_press_scale_div;
}

int bme680_protoseed_init(bme680_t *dev)
{
    int res = bme680_init(dev, &bme680_params[0]);
    if (res != BME680_OK) {
        return res;
    }

    /* 1. Lecture de reference thermique avec le MCP9808 (0x18) */
    mcp9808_t mcp;
    int32_t mcp_centi = 0;
    int has_mcp = (mcp9808_init(&mcp, I2C_DEV(0), MCP9808_ADDR) == 0 &&
                   mcp9808_read_centi_c(&mcp, &mcp_centi) == 0);

    /* 2. Premiere mesure BME680 pour caler la temperature et la pression initiale */
    if (bme680_force_measurement(dev) == BME680_OK) {
        uint16_t dur_ms = bme680_get_duration(dev);
        ztimer_sleep(ZTIMER_MSEC, (dur_ms > 0) ? (dur_ms + 20) : 100);

        bme680_field_data_t raw;
        if (bme680_get_data(dev, &raw) == BME680_OK) {
            if (has_mcp) {
                float ref_temp_c = (float)mcp_centi / 100.0f;
                s_temp_offset_c = ref_temp_c - (float)raw.temperature;
            }
            float raw_press_hpa = (float)raw.pressure / 100.0f;
            if (raw_press_hpa > 100.0f && BME680_INIT_REF_PRESS_HPA > 100.0f) {
                s_press_scale_div = raw_press_hpa / BME680_INIT_REF_PRESS_HPA;
            }
        }
    }

    return BME680_OK;
}

int bme680_protoseed_read(bme680_t *dev, bme680_protoseed_data_t *out)
{
    bme680_field_data_t raw;

    if (bme680_force_measurement(dev) != BME680_OK) {
        return -1;
    }

    uint16_t dur_ms = bme680_get_duration(dev);
    ztimer_sleep(ZTIMER_MSEC, (dur_ms > 0) ? (dur_ms + 20) : 100);

    if (bme680_get_data(dev, &raw) != BME680_OK) {
        return -2;
    }

    out->temperature_c = (float)raw.temperature + s_temp_offset_c;
    out->pressure_hpa  = ((float)raw.pressure / 100.0f) / s_press_scale_div;
    out->humidity_pct  = (float)raw.humidity;

    return 0;
}
