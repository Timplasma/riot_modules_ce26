# Câblage de la carte ThingSAT (charge utile UNANO)

*2026-12-16. Établi à partir de la configuration de la carte dans le code (`boards/nucleo-l432kc-protoseed/include/board.h` et `periph_conf.h`) et des pilotes. Les cases « à compléter » demandent la carte physique ou son schéma.*

## 1. Vue d'ensemble

```
                         ┌──────────────────────────────┐
 Raspberry Pi Zero WH ◄──┤ UART 0 (USART2)  PA2 / PA3   │
 (carte SD)              │   + USB du ST-Link (console) │
                         │                              │
 PEPS (STM32) ◄─────────►┤ UART 1 (USART1)  PB6 / PB7   │
                         │                              │
 BME680   0x76 ─┐        │   Nucleo-L432KC              │
 MCP9808  0x18 ─┤        │   (STM32L432KC, 64 Ko RAM)   │
 MPU6050  0x68 ─┼─ I2C ──┤ I2C1  PA9 (SCL) / PA10 (SDA) │
 XA1110   0x10 ─┘        │                              │
                         │ SPI3  PB3 / PB4 / PB5        ├──── WM1302 (SX1302 + 2 × SX1250)
                         │ NSS PB1, RESET PB0           │     concentrateur LoRa, version SPI
                         └──────────────────────────────┘     antenne 868 MHz
```

## 2. Concentrateur LoRa WM1302 (bus SPI)

Il faut la **version SPI** du WM1302 : le format mini-PCIe a le même brochage que le RAK5146, la référence « Corecell » de Semtech. La version USB ne fonctionne pas avec ce firmware.

| Signal | Broche STM32 | Broche Nano | Remarque |
|---|---|---|---|
| SCK | PB3 | D13 | SPI3, 5 MHz |
| MISO | PB4 | D12 | |
| MOSI | PB5 | D11 | |
| NSS | PB1 | D6 | sélection gérée par logiciel : SPI3 est partagé avec le module SX1280 du Mikrobus (sélection sur PA5, A4) |
| RESET | PB0 | D3 | |
| GPIO6 du SX1302 | PA4 | A3 | |

Le microcontrôleur ne parle qu'au SX1302. Les deux radios SX1250 sont pilotées à travers lui : c'est le SX1302 qui relaie les commandes SPI. Seule la radio A (chaîne RF 0) peut émettre.

À compléter : alimentation du WM1302 (3,3 V, courant de pointe en émission), référence de l'antenne, longueur et type du câble d'antenne.

## 3. Bus I2C (capteurs et GNSS)

Bus I2C1 : SCL sur PA9, SDA sur PA10, à 100 kHz.

| Composant | Adresse | Mesures | Remarque |
|---|---|---|---|
| BME680 | 0x76 | température, pression, humidité | étalonné en température au démarrage, à partir du MCP9808 |
| MCP9808 | 0x18 | température de la carte | |
| MPU6050 | 0x68 | accélération, vitesse angulaire | |
| XA1110 (GNSS) | 0x10 | trames NMEA | avec `GPS_I2C_ENABLE=1` ; adresse modifiable par `GPS_I2C_ADDR` |

À compléter : résistances de tirage du bus (valeur, emplacement), longueur des câbles des capteurs extérieurs, tenue au froid.

## 4. Liaisons série

| UART | Périphérique | Broches | Vitesse | Usage |
|---|---|---|---|---|
| UART 0 | USART2 | TX PA2, RX PA3 | 115 200 bauds | **Raspberry Pi Zero** (carte SD). Ce sont aussi les broches du port série USB du ST-Link : en test, c'est la console (`STDIO_TARGET=uart0`). En vol, il n'y a pas de console (`STDIO_TARGET=null`). |
| UART 1 | USART1 | RX PB6, TX PB7 | 115 200 bauds | **PEPS** (`PEPS_UART_DEV = UART_DEV(1)`). Les broches vont vers le connecteur mini-PCIe **ou** vers le Mikrobus, selon les cavaliers JP3/JP4. |

**Conflit à connaître** : l'UART 1 est aussi celle du GNSS quand il fonctionne en mode UART (9600 bauds). Avec le PEPS branché, le GNSS doit être lu en I2C. La compilation s'arrête si `PEPS_TELEMETRY_POLL_ENABLE=1` est demandé sans `GPS_I2C_ENABLE=1`.

À compléter : position de JP3/JP4 pour le PEPS, câble et connecteur vers le PEPS et vers la Raspberry Pi, niveaux logiques (3,3 V des deux côtés ?), masse commune.

## 5. Autres broches déclarées (non utilisées par la charge utile)

| Fonction | Broche |
|---|---|
| CAN RX / TX | PA12 (D10) / PA11 (D2) |
| INT1 | PA7 |
| PWM1 / PWM2 | PA8 (D9) / PA6 |
| SENS1 / SENS2 | PA1 / PA0 |
| SX1280 (Mikrobus) : NSS / DIO1 | PA5 (A4) / PB8 |

## 6. À compléter avec la carte physique

- Schéma ou photo annotée de l'assemblage (Nucleo, carte support, WM1302, capteurs, GNSS).
- Bilan d'alimentation : consommation au repos, en réception et en émission, et autonomie avec la batterie du PEPS.
- Connecteurs et longueurs de câbles, fixations, isolation thermique.
- Antennes : LoRa 868 MHz (gain, position) et GNSS.
