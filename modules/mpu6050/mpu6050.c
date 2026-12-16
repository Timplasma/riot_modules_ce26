#include "mpu6050.h"
#include "ztimer.h"

#define REG_PWR_MGMT_1  (0x6B)
#define REG_ACCEL_XOUT  (0x3B)
#define REG_GYRO_XOUT   (0x43)

/* Sensibilites utilisees avec les plages par defaut du MPU6050 :
 * accelerometre +/-2 g et gyroscope +/-250 deg/s. */
#define LSB_PER_G       (16384)
#define LSB_PER_DPS     (131)

// Sort le capteur du mode veille et attend sa stabilisation.
static int wake_sensor(i2c_t dev, uint8_t addr)
{
    i2c_acquire(dev);
    int res = i2c_write_reg(dev, addr, REG_PWR_MGMT_1, 0x01, 0);
    i2c_release(dev);
    ztimer_sleep(ZTIMER_MSEC, 20);
    return res;
}

// Tente jusqu'a trois fois la lecture d'un registre avant de signaler un echec.
static int read_reg_retry(i2c_t dev, uint8_t addr, uint8_t reg, uint8_t *buf, size_t len)
{
    for (int i = 0; i < 3; i++) {
        i2c_acquire(dev);
        int res = i2c_read_regs(dev, addr, reg, buf, len, 0);
        i2c_release(dev);
        if (res == 0) {
            return 0;
        }
        ztimer_sleep(ZTIMER_MSEC, 5);
    }
    return -1;
}

// Enregistre le bus et l'adresse, puis reveille le capteur.
int mpu6050_init(mpu6050_t *sensor, i2c_t dev, uint8_t addr)
{
    sensor->dev = dev;
    sensor->addr = addr;

    // Reinitialise les angles cumules pour cette nouvelle initialisation.
    sensor->angle_x_ddeg = 0;
    sensor->angle_y_ddeg = 0;
    sensor->angle_z_ddeg = 0;

    int res_wake = wake_sensor(dev, addr);

    // Initialise le repere temporel utilise pour integrer la vitesse angulaire.
    sensor->last_ms = ztimer_now(ZTIMER_MSEC);

    return (res_wake < 0) ? -1 : 0;
}

// Lit acceleration et vitesse angulaire, puis met a jour les angles cumules.
int mpu6050_read(mpu6050_t *sensor, mpu6050_data_t *data)
{
    uint8_t acc_buf[6];
    uint8_t gyro_buf[6];

    // Lit les trois axes d'acceleration ; en cas d'echec, relance le bus et le capteur.
    if (read_reg_retry(sensor->dev, sensor->addr, REG_ACCEL_XOUT, acc_buf, 6) < 0) {
        // Reinitialise le peripherique I2C STM32 et reveille le capteur
        i2c_init(sensor->dev);
        (void)wake_sensor(sensor->dev, sensor->addr);
        return -1;
    }

    // Lit les trois axes du gyroscope avec la meme procedure de recuperation.
    if (read_reg_retry(sensor->dev, sensor->addr, REG_GYRO_XOUT, gyro_buf, 6) < 0) {
        i2c_init(sensor->dev);
        (void)wake_sensor(sensor->dev, sensor->addr);
        return -2;
    }

    // Si les 6 octets d'accel sont nuls, le capteur est repasse en veille -> reveil
    if ((acc_buf[0] | acc_buf[1] | acc_buf[2] | acc_buf[3] | acc_buf[4] | acc_buf[5]) == 0) {
        (void)wake_sensor(sensor->dev, sensor->addr);
        return -3;
    }

    // Calcule le temps ecoule depuis la mesure precedente pour integrer les angles.
    mpu6050_t *mut_sensor = sensor;
    uint32_t now_ms = ztimer_now(ZTIMER_MSEC);
    uint32_t dt_ms = now_ms - mut_sensor->last_ms;
    mut_sensor->last_ms = now_ms;

    // Assemble chaque paire d'octets (poids fort puis poids faible) en valeur signee.
    int16_t ax_raw = (int16_t)((acc_buf[0] << 8) | acc_buf[1]);
    int16_t ay_raw = (int16_t)((acc_buf[2] << 8) | acc_buf[3]);
    int16_t az_raw = (int16_t)((acc_buf[4] << 8) | acc_buf[5]);

    // Convertit les valeurs brutes en centiemes de m/s2 (1 g = 9,81 m/s2).
    data->ax_cms2 = ((int32_t)ax_raw * 981) / LSB_PER_G;
    data->ay_cms2 = ((int32_t)ay_raw * 981) / LSB_PER_G;
    data->az_cms2 = ((int32_t)az_raw * 981) / LSB_PER_G;

    // Assemble les mesures brutes du gyroscope pour les trois axes.
    int16_t gx_raw = (int16_t)((gyro_buf[0] << 8) | gyro_buf[1]);
    int16_t gy_raw = (int16_t)((gyro_buf[2] << 8) | gyro_buf[3]);
    int16_t gz_raw = (int16_t)((gyro_buf[4] << 8) | gyro_buf[5]);

    // Convertit la vitesse angulaire en dixiemes de degre par seconde.
    data->gx_ddeg = ((int32_t)gx_raw * 10) / LSB_PER_DPS;
    data->gy_ddeg = ((int32_t)gy_raw * 10) / LSB_PER_DPS;
    data->gz_ddeg = ((int32_t)gz_raw * 10) / LSB_PER_DPS;

    // Integre la vitesse angulaire sur dt pour obtenir les angles cumules.
    mut_sensor->angle_x_ddeg += (data->gx_ddeg * (int32_t)dt_ms) / 1000;
    mut_sensor->angle_y_ddeg += (data->gy_ddeg * (int32_t)dt_ms) / 1000;
    mut_sensor->angle_z_ddeg += (data->gz_ddeg * (int32_t)dt_ms) / 1000;

    // Copie les angles cumules dans la structure de sortie.
    data->angle_x_ddeg = mut_sensor->angle_x_ddeg;
    data->angle_y_ddeg = mut_sensor->angle_y_ddeg;
    data->angle_z_ddeg = mut_sensor->angle_z_ddeg;

    return 0;
}
