# Firmware de mission (`apps/basic_mission`) : charge utile UNANO

*2026-12-16. Ce document complète le README de `apps/basic_mission`, hérité du projet Thingsat, pour la partie charge utile : capteurs, GNSS en I2C, PEPS, trames TELEMETRY v2 et STAT v2.*

## 1. Rôle

La carte ThingSAT (Nucleo-L432KC + concentrateur LoRa WM1302) :
- lit ses capteurs (BME680, MPU6050, MCP9808), le GNSS XA1110 et la télémétrie du PEPS ;
- fait tourner le plan de vol : détection du décollage, décision de passivation, détection de l'atterrissage ;
- émet périodiquement les trames LoRaWAN décrites dans [01_ICD_trames.md](01_ICD_trames.md), en changeant de canal à chaque trame ;
- écoute et retransmet au besoin les trames d'autres ballons (fonction relais héritée de Thingsat).

## 2. Organisation du logiciel

```
                 ┌───────────────────────── fil de mesure (toutes les 10 s, 60 s après l'atterrissage)
 BME680 ─┐       │   lit chaque capteur indépendamment (avec réinitialisation en cas de panne)
 MPU6050 ├─ I2C ─┤   lit l'état GNSS et, si activé, la télémétrie du PEPS (UART 1)
 MCP9808 ┘       │   ──► data_hub.c   (dernière mesure, âge et validité de chaque source)
 XA1110 ── I2C ──┤   ──► flight_plan.c (phases, événements, altitudes)
                 └──────────────────────────────────────────────────────────────────────
                 ┌───────────────────────── fil de la passerelle (lgw_cmd.c)
 WM1302 ── SPI ──┤   réception LoRa en continu
                 │   toutes les PERIODIC_CALLBACK_IN_SEC s, ou tout de suite après
                 │   lgw_request_period_cb() : mission_period_cb()
                 │     → type de trame suivant dans MISSION_MESSAGES_TYPE
                 │     → canal suivant du plan (compteur modulo 8)
                 │     → construction (telemetry.c, stat.c), chiffrement, émission
                 └──────────────────────────────────────────────────────────────────────
```

| Fichier | Rôle |
|---|---|
| `main.c` | initialisation, fil de mesure, démarrage de la passerelle |
| `data_hub.c` / `.h` | concentre les mesures (capteurs ThingSAT et PEPS) et construit le bloc capteurs de 58 octets, avec les valeurs « non disponible » |
| `telemetry.c` | construit TELEMETRY v2 : position GNSS, état du plan de vol et bloc capteurs |
| `stat.c`, `lorawan_stat_payload.h` | STAT v2 |
| `flight_plan.c` / `.h` | plan de vol (Tim) ; voir [modeles/Specification_plan_de_vol.md](modeles/Specification_plan_de_vol.md) |
| `peps_link.c` / `.h` | protocole avec le PEPS (Théo) ; voir [modeles/Protocole_PEPS.md](modeles/Protocole_PEPS.md) |
| `mission.c` / `.h` | choix et construction de chaque trame, paramètres radio |
| `endpoints*.inc` | identité LoRaWAN (DevAddr et clés) ; voir [05_Gestion_cles.md](05_Gestion_cles.md) |
| `decoder/` | décodeur du serveur réseau et outils sol |

**Capteur en panne** : un capteur absent au démarrage, ou en erreur de lecture 3 fois de suite, n'est plus lu. Ses champs partent avec la valeur « non disponible », et sa réinitialisation est retentée toutes les 6 mesures. Les autres capteurs, le GNSS et le plan de vol continuent (`SENSOR_MAX_READ_ERRORS` et `SENSOR_REINIT_PERIOD` dans `main.c`).

## 3. Options de compilation

À passer sur la ligne `make`, par exemple `make PROD=1 GPS_I2C_ENABLE=1`. **Faire `make clean` à chaque changement d'options**, sinon une partie du code peut rester compilée avec les anciennes.

| Option | Par défaut | Rôle |
|---|---|---|
| `BOARD` | `nucleo-l432kc-protoseed` | carte cible |
| `ENABLE_GPS` | — | **toujours `0` avec le WM1302** : il ne gère pas l'horodatage fin des trames. Cette option concerne le GPS du concentrateur, pas le GNSS de la charge utile. |
| `PROD` | `0` | `1` = réglages de vol et clés de `endpoints_prod.inc` (§ 4) |
| `GPS_I2C_ENABLE` | `0` | `1` = GNSS XA1110 lu en I2C (adresse `GPS_I2C_ADDR`, 0x10 par défaut). Obligatoire si le PEPS est interrogé. |
| `STDIO_TARGET` | `null` | console : `null` = aucune (vol), `uart0` = USB du ST-Link (tests), `ra` = même UART 0, vers la Raspberry Pi |
| `PEPS_TELEMETRY_POLL_ENABLE` | `0` | `1` = interroger le PEPS sur l'UART 1 à chaque mesure |
| `PEPS_TEST_DATA` | `0` | `1` = valeurs PEPS fictives (PEPS non branché) |
| `TELEMETRY_V2_DEBUG_PRINT` | `0` | `1` = affiche chaque TELEMETRY v2 en hexadécimal sur la console (lignes `TLMV2`) |
| `MISSION_SF` | 7 (dév.) / 10 (prod.) | SF des trames sans réglage propre (APRS LoRaWAN, EWSS) |
| `MISSION_TELEMETRY_SF` | `MISSION_SF` / 9 | SF de TELEMETRY v2 |
| `MISSION_STAT_SF` | `MISSION_SF` / 10 | SF de STAT v2 |
| `MISSION_RF_POWER` | 12 / 16 dBm | puissance d'émission |
| `PERIODIC_CALLBACK_IN_SEC` | 30 / 60 s | période d'émission |
| `MISSION_MESSAGES_TYPE` | voir § 4 | liste des types de trames émises à tour de rôle |
| `ENDPOINTS_INC` | `endpoints_dev.inc` / `endpoints_prod.inc` | fichier d'identité LoRaWAN ; peut pointer hors du dépôt |
| `LGW_AUTOSTART_ENABLE` | `1` | démarre la passerelle au lancement |
| `ENABLE_WDT_ZTIMER` | `0` | chien de garde logiciel : **désactivé par défaut**, à décider pour le vol |

## 4. Développement et production

| | Développement (`PROD=0`) | Production (`PROD=1`) |
|---|---|---|
| Clés (publiques, décision du 28/12) | `endpoints_dev.inc` | `endpoints_prod.inc` par défaut, ou `ENDPOINTS_INC=…` : le fichier doit contenir l'EUI du WM1302 ([05_Gestion_cles.md](05_Gestion_cles.md)) |
| Période | 30 s | 60 s |
| Puissance | 12 dBm | 16 dBm |
| SF | tout en SF7 | TELEMETRY v2 en SF9, STAT v2 et les autres en SF10 |
| Trames | TELEMETRY v2, APRS LoRaWAN, TELEMETRY v2, APRS AX.25, TELEMETRY v2, EWSS, TELEMETRY v2, STAT v2 | TELEMETRY v2, APRS LoRaWAN, APRS AX.25, TELEMETRY v2, EWSS, STAT v2 |
| APRS AX.25 | 868,3 MHz, 250 kHz, SF7, 14 dBm | 869,525 MHz, 125 kHz, SF11, CR 4/8, 27 dBm, mot de synchronisation 0x12 (réglages TinyGS) |

En développement, la liste de 8 trames et le plan de 8 canaux ont la même longueur : chaque type de trame part donc toujours sur le même canal. En production (liste de 6), les types tournent sur tous les canaux.

## 5. Commandes types

```bash
cd ~/thingsat_dev/riot_modules_ce26/apps/basic_mission
make clean

# Banc, vrais capteurs, console USB, PEPS fictif, SF et période de vol
make BOARD=nucleo-l432kc-protoseed ENABLE_GPS=0 GPS_I2C_ENABLE=1 STDIO_TARGET=uart0 PEPS_TEST_DATA=1 \
     MISSION_SF=10 MISSION_TELEMETRY_SF=9 MISSION_STAT_SF=10 PERIODIC_CALLBACK_IN_SEC=60 -j 8 flash

# Vol : pas de console, vrai PEPS ; le fichier d'identité doit contenir l'EUI du WM1302 de vol
make BOARD=nucleo-l432kc-protoseed ENABLE_GPS=0 PROD=1 GPS_I2C_ENABLE=1 PEPS_TELEMETRY_POLL_ENABLE=1 \
     ENDPOINTS_INC=<fichier d'identité> -j 8 flash
```

L'application de test `tests/test_telemetry_v2` simule toutes les sources de données et sert aux essais radio et à la démo de 3 minutes (`SIM_DEMO=1`). Voir son README et [06_Plan_et_rapport_de_tests.md](06_Plan_et_rapport_de_tests.md).

## 6. Limitations connues

| Point | Conséquence | Statut |
|---|---|---|
| **La passivation n'est pas transmise au PEPS** : le plan de vol la décide, mais rien n'appelle `peps_passivate_all()`. Les commandes elles-mêmes fonctionnent depuis les tests de Théo | en vol, la passivation n'est pas exécutée | Tim et Théo ([07_Reste_a_faire_Tim_Theo.md](07_Reste_a_faire_Tim_Theo.md), § 3) |
| Le plan de vol exige le BME680 **et** le MPU6050 au sol | si l'un manque au lancement, le plan de vol reste bloqué avant le décollage | mode dégradé à définir avec Tim |
| L'en-tête TELEMETRY v2 dépend du MPU6050 pour l'altitude barométrique, la pression et la température | ces 3 champs sont « non disponible » si l'IMU est en panne (ils restent dans le bloc capteurs) | correction prévue (`telemetry.c`) |
| Le compteur FCnt repart de 0 à chaque redémarrage (ABP) | rejet des trames par un serveur réseau qui vérifie le compteur | désactiver la vérification côté serveur ([04_Segment_sol.md](04_Segment_sol.md)) |
| Le chien de garde est désactivé par défaut | pas de redémarrage automatique en cas de blocage | à décider |
| La trame immédiate après la passivation n'existe que dans la démo | en vol, le sol l'apprend à la trame suivante (60 s au plus) | ajout possible (`lgw_request_period_cb()`) |
| APRS AX.25 en production : mot de synchronisation 0x12 de TinyGS, appliqué depuis le 28/12 (`lgw_pkt_tx_s.sync_word`) | jamais émis en vrai | à vérifier (essai T14) |
| APRS LoRaWAN : texte d'environ 98 o en SF10, au-delà des 51 o autorisés par le LoRaWAN EU868 | un serveur réseau peut le rejeter ; environ 11 s d'émission par heure | accepté (décision du 28/12) |
| Puissance LoRaWAN de 16 dBm en production | conforme à la limite de 25 mW ERP si le gain net de l'antenne (gain moins pertes de câble) ne dépasse pas 0 dBi environ | gardée (décision du 28/12) ; à justifier avec la fiche de l'antenne |
| Avec `PROD=1`, une carte absente du fichier d'identité n'émet rien (`no endpoint`) | la carte d'essai n'est pas dans `endpoints_prod.inc` | voir [00_Passation.md](00_Passation.md), § 6 |
| STAT v2 : position à environ 300 m × 600 m près | la position précise vient de TELEMETRY v2 et d'APRS | accepté |
| `vbat` et `ts` de STAT v2 ne sont pas mesurés | toujours 0 | — |
