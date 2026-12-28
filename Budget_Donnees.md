# Budget de données — UNANO

Ce document fait le bilan des données de la mission : ce que chaque capteur produit, ce qui est stocké sur la carte SD et ce qui est transmis par radio (trames TELEMETRY v2 et STAT v2).

Les chiffres viennent du classeur [Budget_Donnees_v2.xlsx](Budget_Donnees_v2.xlsx), qui recalcule tout quand on modifie une entrée. La feuille « Corrections » du classeur liste les changements apportés au budget initial (`Budget_Donnees.xlsx`).

**Ce qui reste à confirmer** est marqué *(hypothèse)* : la fréquence d'envoi du PEPS, le modèle et les unités de l'IMU, la taille réelle des trames APRS et le format du journal SD.

---

## 1. Synthèse

| Indicateur | Valeur | Limite | Statut |
|---|---|---|---|
| Débit total vers la SD | 186 o/s | — | |
| Volume SD sur 3 h | 1,92 Mo | 8 Go | ✅ 0,02 % de la carte |
| Occupation de la console OpenLog (journal texte, 115 200 bauds) | 4,8 % | 100 % | ✅ |
| TELEMETRY v2 : taille du contenu utile | 87 o | 115 o (SF9) | ✅ 28 o de marge |
| TELEMETRY v2 : temps d'émission | 0,554 s | — | |
| STAT v2 : taille du contenu utile | 42 o | 51 o (SF10) | ✅ 9 o de marge |
| STAT v2 : temps d'émission | 0,657 s | — | |
| Sous-bande g (865–868 MHz) | 20,5 s/h | 36 s/h (1 %) | ✅ 57 % |
| Sous-bande g1 (868,0–868,6 MHz) | 12,3 s/h | 36 s/h (1 %) | ✅ 34 % |
| Sous-bande g3 (869,4–869,65 MHz) | 32,2 s/h | 360 s/h (10 %) | ✅ 9 % |
| Trames du cycle trop grandes | **1** (APRS LoRaWAN) | 0 | ⚠️ à corriger (§ 6) |
| Réception d'une TELEMETRY v2 au sol | toutes les 180 s en moyenne | | |
| Réception d'une STAT v2 au sol (position robuste) | toutes les 360 s | | |

---

## 2. Hypothèses

| Paramètre | Valeur | Source |
|---|---|---|
| Durée de vol nominale | 1,5 h | budget initial |
| Durée de dimensionnement (avec marge) | 3 h | budget initial (commentaire « 3 h de vol ») |
| Capacité de la carte SD | 8 Go | budget initial |
| Période d'émission radio | 60 s | `PERIODIC_CALLBACK_IN_SEC` (prod) |
| Bande passante / préambule LoRa | 125 kHz / 8 symboles | `mission.c`, `MISSION_PREAMBLE_LEN` |
| SF TELEMETRY v2 / STAT v2 | 9 / 10 | `MISSION_TELEMETRY_SF`, `MISSION_STAT_SF` |
| SF APRS LoRaWAN et EWSS | 10 | `MISSION_SF` |
| SF / CR de l'APRS AX.25 | 11 / 4/8 | `TINYGS_*` |
| En-tête + MIC LoRaWAN | 13 o | MHDR 1 + DevAddr 4 + FCtrl 1 + FCnt 2 + FPort 1 + MIC 4 |
| En-tête d'un enregistrement SD | 6 o *(hypothèse)* | type u8 + longueur u8 + horodatage u32 (ms) |
| Facteur d'un journal texte | ×3 *(hypothèse)* | CSV via OpenLog comparé au binaire |
| Répartition des trames LoRaWAN | 5/8 dans g, 3/8 dans g1 *(hypothèse)* | rotation sur 8 canaux, de 867,1 à 868,5 MHz |

Conventions : little-endian, structures C `packed`, 1 Ko = 1024 o, 1 Mo = 1024 Ko.

---

## 3. Capteurs et variables

Format de **stockage sur la SD**. La radio reprend ces formats dans le bloc capteurs, sauf pour le GPS (§ 5.1).

| Groupe | Origine | Variable | Type | Taille | Unité | Actif |
|---|---|---|---|---|---|---|
| GNSS | module XA1110 (UART ou I2C) | Latitude | int32 | 4 | 1e-7 ° | ✅ |
| GNSS | | Longitude | int32 | 4 | 1e-7 ° | ✅ |
| GNSS | | Altitude | int32 | 4 | mm | ✅ |
| BME | ThingSAT, BME680 (I2C 0x76) | Température | int16 | 2 | 0,01 °C | ✅ |
| BME | | Pression | uint32 | 4 | Pa | ✅ |
| BME | | Humidité | uint16 | 2 | 0,01 %HR | option |
| IMU | ThingSAT, modèle à confirmer | Accéléromètre X, Y, Z | 3 × int16 | 6 | mg | ✅ |
| IMU | | Gyroscope X, Y, Z | 3 × int16 | 6 | 0,1 °/s *(hypothèse)* | ✅ |
| IMU | | Magnétomètre X, Y, Z | 3 × int16 | 6 | mG | ✅ |
| PEPS | sous-système (lien à définir) | Batterie : tension bus | uint16 | 2 | mV | ✅ |
| PEPS | | Batterie : tension shunt | int32 | 4 | µV | ✅ |
| PEPS | | Batterie : courant | int32 | 4 | mA | ✅ |
| PEPS | | Batterie : puissance | int32 | 4 | mW | ✅ |
| PEPS | | Solaire : tension bus | int32 | 4 | mV | ✅ |
| PEPS | | Solaire : courant | int32 | 4 | mA | ✅ |
| PEPS | | Solaire : puissance | int32 | 4 | mW | ✅ |
| PEPS | | Température interne (TMP102) | int16 | 2 | 0,01 °C | ✅ |
| PEPS | | États (payload, solar, discharge) | uint8 | 1 | 2 bits par état | ✅ |
| PEPS | | Masque d'erreurs | uint8 | 1 | bits | ✅ |
| MCP9808 | ThingSAT (I2C 0x18) | Température de la carte | int16 | 2 | 0,01 °C | option |
| Caméra | VGA compressée | Image | — | 35 000 | o/image | désactivée |

**Tailles des groupes actifs** : GNSS 12 o, BME 6 o, IMU 18 o, PEPS 30 o.

**Optimisations possibles pour le PEPS** (non appliquées, le format est défini par l'équipe PEPS) :
- passer la tension shunt, le courant et la puissance en 16 bits, ce qui correspond aux registres natifs de l'INA219 ;
- harmoniser la tension bus solaire en uint16, comme celle de la batterie ;
- le lot PEPS passerait ainsi d'environ 30 à environ 20 o.

---

## 4. Stockage SD (flux complet)

| Groupe | Fréquence | Charge utile | Enregistrement (+6 o) | Débit | Volume / h | Sur 1,5 h | Sur 3 h |
|---|---|---|---|---|---|---|---|
| GNSS | 1 Hz | 12 o | 18 o | 18 o/s | 0,062 Mo | 0,093 Mo | 0,185 Mo |
| BME | 1 Hz | 6 o | 12 o | 12 o/s | 0,041 Mo | 0,062 Mo | 0,124 Mo |
| IMU | 5 Hz | 18 o | 24 o | 120 o/s | 0,412 Mo | 0,618 Mo | 1,236 Mo |
| PEPS | 1 Hz *(hypothèse)* | 30 o | 36 o | 36 o/s | 0,124 Mo | 0,185 Mo | 0,371 Mo |
| **Total** | | | | **186 o/s** | **0,639 Mo** | **0,958 Mo** | **1,916 Mo** |

- **Il reste environ 7,998 Go libres sur 8 Go** : la capacité de la carte ne pose aucun problème.
- **En journal texte via OpenLog** : environ 558 o/s, soit 5,7 Mo pour 3 h. À 115 200 bauds, cela occupe **4,8 % de la console**. À 9600 bauds, le débit monterait à 58 % : à éviter, car des pertes de caractères GNSS sont déjà constatées à cette vitesse.
- **La radio ne transporte pas ce flux complet.** Elle envoie un instantané par trame (§ 5). Le flux complet, notamment l'IMU à 5 Hz, n'existe que sur la SD.

---

## 5. Trames radio

### 5.1 TELEMETRY v2 — FPort 7, SF9 (lien de données)

L'en-tête est implémenté dans le firmware (`lorawan_telemetry_payload.h`, branche `add_data_handling`). Le bloc capteurs v1 est **une proposition** à valider avec l'équipe PEPS.

| Octets | Champ | Type | Taille | Unité | Remarque |
|---|---|---|---|---|---|
| **En-tête** | | | **28** | | |
| 0 | version | uint8 | 1 | — | = 1 |
| 1 | status | uint8 | 1 | bits | bits 0-1 : mode d'émission ; bit 6 : ftime ; bit 7 : fix GNSS |
| 2 | txpower | uint8 | 1 | dBm | |
| 3–6 | localtime | uint32 | 4 | s (epoch) | heure RTC, réglée par le GNSS |
| 7–10 | latitude | float | 4 | ° | |
| 11–14 | longitude | float | 4 | ° | |
| 15–16 | altitude | uint16 | 2 | m | |
| 17–18 | seconds_since_last_fix | uint16 | 2 | s | |
| 19 | satellites_tracked | uint8 | 1 | — | |
| 20 | fix_quality | uint8 | 1 | — | |
| 21–22 | speed_kph | uint16 | 2 | km/h | bug connu : en nœuds si la trame VTG manque |
| 23–24 | true_track_degrees | int16 | 2 | ° | |
| 25–26 | sensors_age | uint16 | 2 | s | 0xFFFF = aucun bloc reçu |
| 27 | sensors_len | uint8 | 1 | o | taille du bloc qui suit |
| **Bloc capteurs v1** *(proposition)* | | | **59** | | |
| 28 | block_version | uint8 | 1 | — | = 1 |
| 29 | valid_mask | uint8 | 1 | bits | bit 0 : PEPS ; bit 1 : BME ; bit 2 : IMU |
| 30–32 | age_peps, age_bme, age_imu | 3 × uint8 | 3 | s (≤ 255) | âge du dernier lot de chaque source |
| 33–62 | lot PEPS (§ 3, dans le même ordre) | — | 30 | — | recopié tel quel |
| 63–64 | BME : température | int16 | 2 | 0,01 °C | |
| 65–68 | BME : pression | uint32 | 4 | Pa | |
| 69–74 | IMU : accéléromètre X, Y, Z | 3 × int16 | 6 | mg | dernier échantillon |
| 75–80 | IMU : gyroscope X, Y, Z | 3 × int16 | 6 | 0,1 °/s | |
| 81–86 | IMU : magnétomètre X, Y, Z | 3 × int16 | 6 | mG | |

| Synthèse | |
|---|---|
| Contenu utile / trame complète | 87 o / 100 o |
| Taille maximale en SF9 | 115 o, soit **28 o de marge** (humidité, MCP9808, minimum et maximum de l'IMU…) |
| Temps d'émission | 0,554 s (123 symboles de charge utile) |

Le GPS est déjà dans l'en-tête, il n'est pas répété dans le bloc. Le bloc n'est envoyé que s'il tient en entier.

### 5.2 STAT v2 — FPort 8, SF10 (lien robuste : position et statistiques)

C'est STAT sans le bloc ranging, sans autre compactage (`lorawan_stat_payload.h`).

| Octets | Champ | Type | Taille | Unité | Remarque |
|---|---|---|---|---|---|
| 0–3 | tx_uscount | uint32 | 4 | µs | compteur du SX1302 à l'émission |
| 4–7 | tx_trigcount | uint32 | 4 | µs | compteur au dernier PPS (0 avec le WM1302 en `ENABLE_GPS=0`) |
| 8 | status | uint8 | 1 | bits | bit 7 : fix GNSS |
| 9 | txpower | uint8 | 1 | dBm | |
| 10–13 | uptime | uint32 | 4 | s | temps depuis le démarrage |
| 14–17 | localtime | uint32 | 4 | s (epoch) | |
| 18–31 | rx, rx_bad_crc, rx_friends, rx_bad_mic, rx_replay, tx, tx_repeat | 7 × uint16 | 14 | trames | `rx_replay` n'est jamais incrémenté |
| 32–34 | latitude | 24 bits | 3 | `pack_coord.c` | précision ≈ 1,2 m |
| 35–37 | longitude | 24 bits | 3 | `pack_coord.c` | précision ≈ 2,4 m |
| 38–39 | altitude | uint16 | 2 | m | |
| 40 | vbat | uint8 | 1 | — | toujours 0 (non implémenté) |
| 41 | ts | uint8 | 1 | — | toujours 0 (non implémenté) |

| Synthèse | |
|---|---|
| Contenu utile / trame complète | 42 o / 55 o |
| Taille maximale en SF10 | 51 o, soit **9 o de marge** |
| Temps d'émission | 0,657 s (environ 1,4 s en SF11) |

⚠️ **Point ouvert** : sans fix, la position vaut 0,0. Pour une trame dont le rôle est de localiser le ballon, il vaudrait mieux envoyer la **dernière position connue avec son âge**.

---

## 6. Cycle d'émission et temps d'émission (prod)

Un message toutes les 60 s, dans cet ordre (cycle de 6 messages, soit 6 minutes) :

| # | Message | FPort | Bande | SF | Contenu utile | Trame | Maximum | Conforme | Temps d'émission | Par heure |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | TELEMETRY v2 | 7 | LoRaWAN | 9 | 87 o | 100 o | 115 o | ✅ | 0,554 s | 5,54 s |
| 2 | APRS LoRaWAN | 14 | LoRaWAN | 10 | ≈ 98 o *(estimation)* | 111 o | 51 o | ⚠️ **non** | 1,108 s | 11,08 s |
| 3 | APRS AX.25 | — | 869,525 MHz | 11 (CR 4/8) | ≈ 95 o *(estimation)* | 95 o | 255 o | ✅ | 3,215 s | 32,15 s |
| 4 | TELEMETRY v2 | 7 | LoRaWAN | 9 | 87 o | 100 o | 115 o | ✅ | 0,554 s | 5,54 s |
| 5 | EWSS | 17 | LoRaWAN | 10 | 16 o | 29 o | 51 o | ✅ | 0,412 s | 4,12 s |
| 6 | STAT v2 | 8 | LoRaWAN | 10 | 42 o | 55 o | 51 o | ✅ | 0,657 s | 6,57 s |

| Sous-bande | Temps d'émission | Limite | Occupation |
|---|---|---|---|
| g (865–868 MHz, 1 %) | 20,53 s/h | 36 s/h | 57 % ✅ |
| g1 (868,0–868,6 MHz, 1 %) | 12,32 s/h | 36 s/h | 34 % ✅ |
| g3 (869,4–869,65 MHz, 10 %) | 32,15 s/h | 360 s/h | 9 % ✅ |

Au total, les trames LoRaWAN occupent 32,8 s par heure. **Même si elles tombaient toutes dans une seule sous-bande, on resterait sous 36 s/h.**

⚠️ **L'APRS LoRaWAN dépasse la taille autorisée.** Son texte d'environ 98 octets (indicatif, position, commentaire, EUI de la passerelle) dépasse les **51 octets autorisés en SF10**, et un serveur réseau peut le rejeter. Deux solutions :
- l'émettre en **SF9** (115 o maximum) ;
- ou le **retirer du cycle**, puisque l'APRS AX.25 transmet déjà la position.

Le temps d'émission indiqué est calculé avec la formule de Semtech : en-tête explicite, CRC activé, optimisation bas débit (LDRO) en SF11 et SF12 à 125 kHz.

---

## 7. Organisation de la collecte

```
 Sources                      Collecteur (Nucleo)                       Sorties
 GNSS (UART/I2C) ───────────► data_hub : dernier lot de chaque ──► TELEMETRY v2 (bloc capteurs, 1 Hz)
 ThingSAT I2C : BME 1 Hz,     source + horodatage + validité
                IMU 5 Hz ───►                                  ──► Journal SD : tous les échantillons
 PEPS (lien à définir) ─────► file d'enregistrements vers la SD     (thread d'écriture séparé)
```

- **Radio** : un instantané du dernier lot de chaque source, avec son âge.
- **SD** : chaque échantillon, horodaté (RTC et millisecondes). OpenLog est recommandé (déjà utilisé en vol), à 115 200 bauds, avec des lignes préfixées (`$GPS`, `$BME`, `$IMU`, `$PEPS`).

---

## 8. Points à valider

1. **PEPS** : fréquence d'envoi réelle (1 Hz supposé), lien (UART ou I2C), et passage éventuel aux registres natifs de 16 bits.
2. **IMU** : modèle monté (elle n'apparaît pas dans le scan I2C actuel) et unité du gyroscope.
3. **BME680** : l'initialisation échoue aujourd'hui à l'adresse 0x76 ; faut-il ajouter l'humidité (+2 o) ?
4. **APRS LoRaWAN** : passer en SF9 ou le retirer du cycle.
5. **STAT v2** : envoyer la dernière position connue et son âge au lieu de 0,0.
6. **Bloc capteurs v1** : valider la disposition avec l'équipe PEPS, et décider de l'usage des 28 o restants.
7. **États PEPS** : 3 états de 2 bits, avec des décalages de 4, 2 et 0 (l'exemple du budget initial utilisait un décalage de 3).
