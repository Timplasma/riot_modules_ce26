# Description des trames radio (ICD) : TELEMETRY v2 et STAT v2

*Version 1, 2026-12-16, mise à jour le 2026-12-28. Référence : le code. En cas de différence, le code fait foi : `apps/basic_mission/lorawan_telemetry_payload.h`, `lorawan_stat_payload.h`, `lorawan_common_payload.h`, `data_hub.c` et `decoder/decoder.js`.*

Ce document décrit, octet par octet, les trames émises par la charge utile ThingSAT. Il sert au segment sol (serveur réseau, décodeur, station SDR) et à toute personne qui doit lire ou modifier ces trames.

## 1. Couches radio et LoRaWAN

| Paramètre | Valeur |
|---|---|
| Bande | EU868, 8 canaux de 125 kHz : 867,1, 867,3, 867,5, 867,7, 867,9, 868,1, 868,3 et 868,5 MHz. La carte change de canal à chaque trame. |
| Modulation | LoRa, largeur de bande 125 kHz, taux de codage 4/5, en-tête explicite, CRC actif, préambule de 8 symboles |
| Mot de synchronisation | `0x34` (LoRaWAN public), sans inversion IQ (trames montantes) |
| LoRaWAN | 1.0.x, activation ABP, trames montantes non confirmées, aucune trame descendante |
| En-tête MAC | `MHDR = 0x40`, `DevAddr` (4 octets), `FCtrl = 0x00`, `FCnt` (2 octets, poids faibles du compteur 32 bits de la carte), `FPort` (1 octet) |
| Données | `FRMPayload` chiffré avec l'AppSKey (AES-128, sans octet ajouté) |
| Intégrité | `MIC` de 4 octets (AES-CMAC avec la NwkSKey) |
| Taille physique | taille PHY = taille du FRMPayload + 13 octets |
| Ordre des octets | **petit-boutiste** (octet de poids faible en premier) pour tous les champs de plusieurs octets |

Le FRMPayload ne peut pas dépasser 222 octets en SF7–SF8, 115 en SF9 et 51 en SF10–SF12 (EU868).

## 2. FPorts utilisés

| FPort | Trame | SF en production | Remarque |
|---|---|---|---|
| 5 | TELEMETRY v1 | — | ancienne version, plus émise |
| 6 | STAT v1 | — | ancienne version, plus émise |
| **7** | **TELEMETRY v2** | SF9 | décrite au § 3 |
| **8** | **STAT v2** | SF10 | décrite au § 5 |
| 14 | APRS (sur LoRaWAN) | SF10 | texte APRS de 96 à 99 o, position au centième de minute (environ 18 m). Au-delà des 51 o autorisés en SF10 : limite acceptée par l'équipe (28/12) |
| 17 | EWSS | SF10 | message d'alerte de 16 octets |
| 20 à 23 | RANGE0 à RANGE3 | — | mesure de distance, non utilisée |

La mission émet aussi une trame **APRS AX.25**, hors LoRaWAN, non chiffrée et sans FCnt :
- en production, sur 869,525 MHz, en SF11, CR 4/8, avec le mot de synchronisation **0x12** de TinyGS (et non 0x34), pour le réseau TinyGS ;
- en développement, sur 868,3 MHz avec 250 kHz de largeur de bande, en SF7.

## 3. TELEMETRY v2 (FPort 7)

Trame de données, émise en SF9 : en-tête de 47 octets suivi du bloc capteurs de 58 octets, soit **105 octets** de FRMPayload, 118 octets PHY et 636 ms d'émission.

### 3.1. En-tête (47 octets)

| Octet | Taille | Type | Champ | Unité ou codage | « Non disponible » |
|---|---|---|---|---|---|
| 0 | 1 | u8 | `version` | format de la trame, vaut 1 | — |
| 1 | 1 | bits | `status` | bits 0–1 : mode d'émission (0 immédiat, 1 horodaté, 2 sur GPS) ; bits 2–5 : réservés ; bit 6 : horodatage fin ; bit 7 : fix GNSS | — |
| 2 | 1 | u8 | `txpower` | puissance d'émission, en dBm | — |
| 3 | 4 | u32 | `localtime` | heure de l'horloge de la carte, en secondes depuis le 1/1/1970 (mise à l'heure par le GNSS) | — |
| 7 | 4 | float32 | `latitude` | degrés | 0 sans fix |
| 11 | 4 | float32 | `longitude` | degrés | 0 sans fix |
| 15 | 2 | u16 | `altitude` | altitude GNSS, en m | 0 sans fix |
| 17 | 2 | u16 | `seconds_since_last_fix` | secondes depuis le dernier fix GNSS | `0xFFFF` sans module GNSS |
| 19 | 1 | u8 | `satellites_tracked` | nombre de satellites suivis | — |
| 20 | 1 | u8 | `fix_quality` | qualité du fix (champ GGA de la trame NMEA) | — |
| 21 | 2 | u16 | `speed_kph` | vitesse, en km/h entiers | — |
| 23 | 2 | i16 | `true_track_degrees` | cap, en degrés | — |
| 25 | 1 | u8 | `flight_phase` | phase du plan de vol (§ 3.3) | — |
| 26 | 1 | u8 | `flight_event` | dernier événement du plan de vol (§ 3.3) | — |
| 27 | 1 | bits | `flight_status` | bit 0 : mesures valides ; 1 : fix GNSS ; 2 : passivation demandée ; 3 : passivation exécutée ; 4 : configuration du PEPS sautée ; 5 : altitude fusionnée valide | — |
| 28 | 4 | u32 | `flight_elapsed_s` | secondes depuis le décollage (0 avant) | — |
| 32 | 4 | i32 | `barometric_altitude_m` | altitude barométrique **par rapport au sol de lancement**, en m | `0x80000000` |
| 36 | 2 | u16 | `pressure_hpa_x10` | pression, en 0,1 hPa | `0xFFFF` |
| 38 | 2 | i16 | `temperature_centi_c` | température (BME680), en 0,01 °C | `0x8000` |
| 40 | 4 | i32 | `estimated_altitude_m` | altitude fusionnée baromètre + GNSS (au-dessus du niveau de la mer), en m | `0x80000000` |
| 44 | 2 | u16 | `sensors_age` | âge, en s, de la source valide la plus récente du bloc capteurs | `0xFFFF` (aucune) |
| 46 | 1 | u8 | `sensors_len` | taille du bloc capteurs qui suit (58) | — |

Les altitudes sont codées sur 32 bits : un entier de 16 bits plafonnerait à 32 767 m, alors que le vol dépasse 35 km.

**Limitation connue** : l'altitude barométrique, la pression et la température de l'en-tête passent à « non disponible » dès que le **MPU6050** est en panne. Elles reprennent en effet le drapeau `measurements_valid` du plan de vol, qui ne dépend que de l'IMU. Les valeurs du BME680 restent toutefois disponibles dans le bloc capteurs (§ 3.2). Correction prévue : utiliser la validité barométrique.

### 3.2. Bloc capteurs, version 1 (58 octets, à partir de l'octet 47)

| Octet (bloc) | Octet (trame) | Taille | Champ | Unité ou codage |
|---|---|---|---|---|
| 0 | 47 | 1 | version du bloc | vaut 1 |
| 1 | 48 | 1 | masque de validité | bit 0 : PEPS ; 1 : BME680 ; 2 : MPU6050 ; 3 : MCP9808. Bit à 1 : la dernière mesure est bonne. |
| 2–5 | 49–52 | 4 × u8 | âges du PEPS, du BME680, du MPU6050 et du MCP9808 | secondes depuis la dernière bonne mesure, de 0 à 254 (plafonné) ; 255 = jamais reçue |
| 6 | 53 | u16 | PEPS : tension du bus batterie | mV |
| 8 | 55 | i32 | PEPS : tension du shunt batterie | µV |
| 12 | 59 | i32 | PEPS : courant batterie | mA |
| 16 | 63 | i32 | PEPS : puissance batterie | mW |
| 20 | 67 | i32 | PEPS : tension du bus solaire | mV |
| 24 | 71 | i32 | PEPS : courant solaire | mA |
| 28 | 75 | i32 | PEPS : puissance solaire | mW |
| 32 | 79 | i16 | PEPS : température | 0,01 °C |
| 34 | 81 | u8 | PEPS : états | bits 4–5 : charge utile ; bits 2–3 : solaire ; bits 0–1 : décharge |
| 35 | 82 | u8 | PEPS : masque d'erreurs | défini par le PEPS |
| 36 | 83 | i16 | BME680 : température | 0,01 °C |
| 38 | 85 | u32 | BME680 : pression | Pa |
| 42 | 89 | u16 | BME680 : humidité | 0,01 % HR |
| 44 | 91 | 3 × i16 | MPU6050 : accélération X, Y, Z | mg |
| 50 | 97 | 3 × i16 | MPU6050 : vitesse angulaire X, Y, Z | 0,1 °/s |
| 56 | 103 | i16 | MCP9808 : température de la carte | 0,01 °C |

**Valeurs « non disponible »** : chaque champ a une valeur réservée qui signale l'absence de mesure : `0x8000` pour un i16, `0xFFFF` pour un u16, `0x80000000` pour un i32, `0xFFFFFFFF` pour un u32 et `0xFF` pour un u8. Les mesures des capteurs ThingSAT sont bornées à la valeur voisine, pour ne jamais être confondues avec elles. Le décodeur les rend en `null`.

**État d'une source**, lu avec son bit de validité et son âge :

| Bit | Âge | État (`status` dans le décodeur) | Champs |
|---|---|---|---|
| 1 | âge de la mesure | `ok` | valeurs mesurées |
| 0 | moins de 255 | `error` : en panne depuis ce nombre de secondes | « non disponible » |
| 0 | 255 | `never_received` : aucune mesure depuis le démarrage | « non disponible » |

L'instant d'une mesure vaut `localtime` moins son âge. Une source en panne n'empêche ni l'envoi de la trame, ni la lecture des autres sources.

### 3.3. Phases et événements du plan de vol

| Valeur | `flight_phase` | `flight_event` |
|---|---|---|
| 0 | `GROUND_INIT` | `NONE` |
| 1 | `THINGSAT_CONFIG` | `SENSOR_CHECK_STARTED` |
| 2 | `PEPS_CONFIG` | `SENSORS_READY` |
| 3 | `PRELAUNCH_NOMINAL` | `PEPS_SKIPPED` |
| 4 | `ASCENT` | `TAKEOFF` |
| 5 | `PASSIVATION_SEQUENCE` (pas encore utilisée) | `PASSIVATION_REQUIRED` |
| 6 | `DESCENT` | `LANDED` |
| 7 | `LANDING` | — |

Le comportement de chaque phase est décrit dans [modeles/Specification_plan_de_vol.md](modeles/Specification_plan_de_vol.md).

## 4. Fréquence d'émission

- **Production** (`PROD=1`, une trame par minute) : TELEMETRY v2, APRS LoRaWAN, APRS AX.25, TELEMETRY v2, EWSS, STAT v2, puis la liste recommence.
- **Développement** (une trame toutes les 30 s) : TELEMETRY v2, APRS LoRaWAN, TELEMETRY v2, APRS AX.25, TELEMETRY v2, EWSS, TELEMETRY v2, STAT v2.

Voir [02_Firmware_mission.md](02_Firmware_mission.md).

## 5. STAT v2 (FPort 8)

Trame robuste, émise en SF10 : **42 octets** de FRMPayload, 55 octets PHY et 657 ms d'émission. Elle reprend STAT v1, sans les statistiques de mesure de distance.

| Octet | Taille | Type | Champ | Unité ou codage |
|---|---|---|---|---|
| 0 | 4 | u32 | `tx_uscount` | compteur en µs du SX1302 au moment de l'émission |
| 4 | 4 | u32 | `tx_trigcount` | compteur de déclenchement du SX1302 |
| 8 | 1 | bits | `status` | comme dans TELEMETRY v2 |
| 9 | 1 | u8 | `txpower` | dBm |
| 10 | 4 | u32 | `uptime` | secondes depuis le démarrage de la carte |
| 14 | 4 | u32 | `localtime` | secondes depuis le 1/1/1970 |
| 18 | 2 | u16 | `rx` | trames reçues par la passerelle de bord |
| 20 | 2 | u16 | `rx_bad_crc` | trames reçues avec un CRC faux |
| 22 | 2 | u16 | `rx_friends` | trames reçues de ballons « amis » |
| 24 | 2 | u16 | `rx_bad_mic` | trames reçues avec un MIC faux |
| 26 | 2 | u16 | `rx_replay` | trames rejouées |
| 28 | 2 | u16 | `tx` | trames émises |
| 30 | 2 | u16 | `tx_repeat` | trames retransmises (fonction relais) |
| 32 | 3 | i24 | `latitude` | entier signé sur 24 bits (voir ci-dessous) |
| 35 | 3 | i24 | `longitude` | entier signé sur 24 bits (voir ci-dessous) |
| 38 | 2 | u16 | `altitude` | altitude GNSS, en m |
| 40 | 1 | u8 | `vbat` | pas encore mesurée (0) |
| 41 | 1 | u8 | `ts` | pas encore mesurée (0) |

**Position compressée** : avec `v` l'entier signé lu sur 24 bits, latitude = `v × 256 × 90 / 8388607` (ou `/ 8388608` si le résultat est négatif), et longitude = la même formule avec 180 au lieu de 90. La précision n'est que d'environ **300 m en latitude et 600 m en longitude**. C'est une limitation acceptée : la position précise arrive par TELEMETRY v2 et par APRS (voir le Design file, § 3.2). Sans fix, la position vaut 0.

## 6. Exemple réel décodé (démo du 2026-12-16, clés de développement)

Trame envoyée aussitôt après la passivation (FCnt 6), telle qu'affichée par `decode_frame.js` :
```
#7 SDR 2026-12-16 19:01:45 SF9 crc=1 DevAddr=fc00ae48 FCnt=6 FPort=7 PHY=118 o (MIC OK)
  GNSS   fix=1 lat=6.8276 lon=-4.9983 alt=20315 m sats=9 localtime=1796894220
  FLIGHT phase=DESCENT event=PASSIVATION_REQUIRED elapsed=4010 s baro_alt=18662 m est_alt=20292 m p=56.6 hPa t=-40.89 C
```

## 7. Décodage au sol

- **`apps/basic_mission/decoder/decoder.js`** : décodeur à charger dans le serveur réseau. Il expose `decodeUplink(input)`, l'interface de TTN v3 et de ChirpStack v4, ainsi que `Decoder` et `Decode` pour les anciennes versions. Il rend les valeurs « non disponible » en `null`, et ajoute `status.peps`, `status.bme`, `status.imu` et `status.mcp` (`ok`, `error` ou `never_received`).
- **`decoder/tools/decode_frame.js`** : décode une trame PHY ou un journal (console de la carte ou lignes `SDR …`), vérifie le MIC et déchiffre.
- **`decoder/tools/ota_kpi.js`** : calcule les indicateurs d'un essai radio (voir [06_Plan_et_rapport_de_tests.md](06_Plan_et_rapport_de_tests.md)).

## 8. Évolution du format

- Tout changement de disposition de l'en-tête TELEMETRY v2 doit augmenter `version` (octet 0). Tout changement du bloc capteurs doit augmenter sa version (octet 47).
- Le décodeur refuse une version inconnue (`unsupported_version` ou `unsupported_sensor_block_version`), au lieu de décoder des valeurs fausses.
- Le firmware vérifie les tailles à la compilation : en-tête = 47 octets, TELEMETRY v2 ≤ 115 octets, STAT v2 ≤ 51 octets.
- Une modification doit être appliquée le même jour au firmware, à `decoder.js` et à ce document, puis le décodeur doit être redéployé sur le serveur réseau.
