# Budget de données — UNANO

Ce document fait le bilan des données de la mission :
- ce que chaque capteur produit ;
- ce qui doit être stocké sur la carte SD ;
- ce qui est transmis par radio, dans les trames TELEMETRY v2 et STAT v2.

*Mis à jour le 2026-12-28 : aligné sur le firmware de la branche `add_data_handling`. La feuille « Corrections » du classeur détaille les changements (n° 13 à 19).*

Les chiffres viennent du classeur [Budget_Donnees_v2.xlsx](Budget_Donnees_v2.xlsx), qui recalcule tout quand on modifie une entrée. Le budget initial de l'équipe est conservé dans `Budget_Donnees.xlsx`.

Documents liés :
- le format des trames octet par octet : [docs/01_ICD_trames.md](docs/01_ICD_trames.md) ;
- la réglementation, les SF et la portée : [Budget_Liaison.md](Budget_Liaison.md).

**Ce qui reste à confirmer** est marqué *(hypothèse)* :
- les fréquences d'enregistrement sur la carte SD, et le format du journal, qui dépendent du lien avec la Raspberry Pi, encore à définir ;
- la taille réelle des trames APRS.

---

## 1. Synthèse

| Indicateur | Valeur | Limite | Statut |
|---|---|---|---|
| Débit total vers la SD | 166 o/s | — | |
| Volume SD sur 3 h | 1,71 Mo | 8 Go | ✅ 0,02 % de la carte |
| Occupation de l'UART 0 vers la Raspberry Pi (journal texte, 115 200 bauds) | 4,3 % | 100 % | ✅ |
| TELEMETRY v2 : taille du contenu utile | 105 o | 115 o (SF9) | ✅ 10 o de marge |
| TELEMETRY v2 : temps d'émission | 0,636 s | — | |
| STAT v2 : taille du contenu utile | 42 o | 51 o (SF10) | ✅ 9 o de marge |
| STAT v2 : temps d'émission | 0,657 s | — | |
| Sous-bande g (865–868 MHz) | 21,6 s/h | 36 s/h (1 %) | ✅ 60 % |
| Sous-bande g1 (868,0–868,6 MHz) | 12,9 s/h | 36 s/h (1 %) | ✅ 36 % |
| Sous-bande g3 (869,4–869,65 MHz) | 32,2 s/h | 360 s/h (10 %) | ✅ 9 % |
| Trames du cycle trop grandes pour leur SF | 1 (APRS LoRaWAN) | 0 | ⚠️ limite acceptée par l'équipe (28/12), § 6 |
| Réception d'une TELEMETRY v2 au sol | toutes les 180 s en moyenne | | |
| Réception d'une STAT v2 au sol (position robuste) | toutes les 360 s | | |

---

## 2. Hypothèses

| Paramètre | Valeur | Source |
|---|---|---|
| Durée de vol nominale | 1,5 h | budget initial |
| Durée de dimensionnement (avec marge) | 3 h | budget initial (commentaire « 3 h de vol ») |
| Capacité de la carte SD | 8 Go | budget initial |
| Période de mesure du firmware | 10 s (60 s après l'atterrissage) | `NOMINAL_POLL_PERIOD_SECONDS` (`flight_plan.c`) |
| Période d'émission radio | 60 s | `PERIODIC_CALLBACK_IN_SEC` (production) |
| Bande passante / préambule LoRa | 125 kHz / 8 symboles | `mission.c`, `MISSION_PREAMBLE_LEN` |
| SF TELEMETRY v2 / STAT v2 | 9 / 10 | `MISSION_TELEMETRY_SF`, `MISSION_STAT_SF` |
| SF APRS LoRaWAN et EWSS | 10 | `MISSION_SF` |
| SF / CR de l'APRS AX.25 | 11 / 4/8 | `TINYGS_*` |
| En-tête + MIC LoRaWAN | 13 o | MHDR 1 + DevAddr 4 + FCtrl 1 + FCnt 2 + FPort 1 + MIC 4 |
| Lien vers la carte SD | Raspberry Pi Zero sur l'UART 0, 115 200 bauds | Design file, 1.1 ; protocole à définir |
| En-tête d'un enregistrement SD | 6 o *(hypothèse)* | type u8 + longueur u8 + horodatage u32 (ms) |
| Facteur d'un journal texte | ×3 *(hypothèse)* | CSV comparé au binaire |
| Répartition des trames LoRaWAN | 5/8 dans g, 3/8 dans g1 | saut de fréquence sur 8 canaux, de 867,1 à 868,5 MHz |

Conventions : petit-boutiste, structures C `packed`, 1 Ko = 1024 o, 1 Mo = 1024 Ko.

---

## 3. Capteurs et variables

Format de **stockage sur la SD**. La radio reprend ces formats dans le bloc capteurs, sauf pour la position GNSS (§ 5.1).

| Groupe | Origine | Variable | Type | Taille | Unité | Actif |
|---|---|---|---|---|---|---|
| GNSS | module XA1110 (I2C) | Latitude | int32 | 4 | 1e-7 ° | ✅ |
| GNSS | | Longitude | int32 | 4 | 1e-7 ° | ✅ |
| GNSS | | Altitude | int32 | 4 | mm | ✅ |
| BME | BME680 (I2C 0x76) | Température | int16 | 2 | 0,01 °C | ✅ |
| BME | | Pression | uint32 | 4 | Pa | ✅ |
| BME | | Humidité | uint16 | 2 | 0,01 % HR | ✅ |
| IMU | MPU6050 (I2C 0x68) | Accélération X, Y, Z | 3 × int16 | 6 | mg | ✅ |
| IMU | | Vitesse angulaire X, Y, Z | 3 × int16 | 6 | 0,1 °/s | ✅ |
| IMU | | Magnétomètre X, Y, Z | — | — | — | ❌ le MPU6050 n'en a pas |
| PEPS | UART 1, 115 200 bauds | Batterie : tension bus | uint16 | 2 | mV | ✅ |
| PEPS | | Batterie : tension shunt | int32 | 4 | µV | ✅ (1) |
| PEPS | | Batterie : courant | int32 | 4 | mA | ✅ |
| PEPS | | Batterie : puissance | int32 | 4 | mW | ✅ (1) |
| PEPS | | Solaire : tension bus | int32 | 4 | mV | ✅ |
| PEPS | | Solaire : courant | int32 | 4 | mA | ✅ |
| PEPS | | Solaire : puissance | int32 | 4 | mW | ✅ (1) |
| PEPS | | Température interne (TMP102) | int16 | 2 | 0,01 °C | ✅ |
| PEPS | | États (charge utile, solaire, décharge) | uint8 | 1 | 2 bits par état | ✅ (1) |
| PEPS | | Masque d'erreurs | uint8 | 1 | bits | ✅ |
| MCP9808 | MCP9808 (I2C 0x18) | Température de la carte | int16 | 2 | 0,01 °C | ✅ |
| Caméra | VGA compressée | Image | — | 35 000 | o/image | désactivée |

(1) Le format convenu prévoit ce champ, mais le PEPS ne l'envoie pas encore dans ses lignes `TM` : il part « non disponible » ([docs/07_Reste_a_faire_Tim_Theo.md](docs/07_Reste_a_faire_Tim_Theo.md), § 1).

**Tailles des groupes actifs** : GNSS 12 o, BME 8 o, IMU 12 o, PEPS 30 o, MCP9808 2 o.

**Optimisations possibles pour le PEPS** (non appliquées : le format est défini par l'équipe PEPS) :
- passer la tension shunt, le courant et la puissance en 16 bits, ce qui correspond aux registres natifs de l'INA219 ;
- harmoniser la tension bus solaire en uint16, comme celle de la batterie ;
- le lot PEPS passerait ainsi d'environ 30 à environ 20 o.

---

## 4. Stockage SD (flux complet)

| Groupe | Fréquence | Charge utile | Enregistrement (+6 o) | Débit | Volume / h | Sur 1,5 h | Sur 3 h |
|---|---|---|---|---|---|---|---|
| GNSS | 1 Hz *(hypothèse)* | 12 o | 18 o | 18 o/s | 0,062 Mo | 0,093 Mo | 0,185 Mo |
| BME | 1 Hz *(hypothèse)* | 8 o | 14 o | 14 o/s | 0,048 Mo | 0,072 Mo | 0,144 Mo |
| IMU | 5 Hz *(hypothèse)* | 12 o | 18 o | 90 o/s | 0,309 Mo | 0,463 Mo | 0,927 Mo |
| PEPS | 1 Hz *(hypothèse)* | 30 o | 36 o | 36 o/s | 0,124 Mo | 0,185 Mo | 0,371 Mo |
| MCP9808 | 1 Hz *(hypothèse)* | 2 o | 8 o | 8 o/s | 0,027 Mo | 0,041 Mo | 0,082 Mo |
| **Total** | | | | **166 o/s** | **0,570 Mo** | **0,855 Mo** | **1,710 Mo** |

- **Ces fréquences sont un besoin de conception, pas encore réalisé.** Le firmware mesure aujourd'hui toutes les 10 s, et le flux vers la Raspberry Pi n'est pas défini ([docs/modeles/Protocole_RaspberryPi.md](docs/modeles/Protocole_RaspberryPi.md)). Ce budget dimensionne donc la carte SD et la liaison pour le cas le plus chargé.
- **Il reste environ 7,998 Go libres sur 8 Go** : la capacité de la carte ne pose aucun problème.
- **En journal texte** : environ 498 o/s, soit 5,1 Mo pour 3 h. À 115 200 bauds, cela occupe **4,3 % de l'UART 0**. À 9600 bauds, l'occupation monterait à 52 % : à éviter.
- **La radio ne transporte pas ce flux complet.** Elle envoie le dernier lot de chaque source à chaque trame (§ 5). Le flux complet, notamment l'IMU à 5 Hz, n'existerait que sur la SD.

---

## 5. Trames radio

### 5.1 TELEMETRY v2 — FPort 7, SF9 (lien de données)

Format implémenté : `lorawan_telemetry_payload.h` et `data_hub.c`. Le détail octet par octet est dans [docs/01_ICD_trames.md](docs/01_ICD_trames.md), § 3.

| Partie | Octets | Taille | Contenu |
|---|---|---|---|
| En-tête : GNSS et horloge | 0–24 | 25 o | version, statut, puissance, heure, latitude et longitude (float32), altitude, âge du fix, satellites, qualité du fix, vitesse, cap |
| En-tête : plan de vol | 25–43 | 19 o | phase, événement, drapeaux, temps de vol, altitude barométrique, pression, température, altitude fusionnée (altitudes sur 32 bits, car le vol dépasse 32 767 m) |
| En-tête : description du bloc | 44–46 | 3 o | âge de la source la plus récente, taille du bloc (58) |
| Bloc capteurs : version, validité, âges | 47–52 | 6 o | version du bloc, masque de validité, âge de chacune des 4 sources (255 = jamais reçue) |
| Bloc capteurs : PEPS | 53–82 | 30 o | lot PEPS (§ 3) |
| Bloc capteurs : BME680 | 83–90 | 8 o | température, pression, humidité |
| Bloc capteurs : MPU6050 | 91–102 | 12 o | accélération et vitesse angulaire (dernier échantillon) |
| Bloc capteurs : MCP9808 | 103–104 | 2 o | température de la carte |

| Synthèse | |
|---|---|
| Contenu utile / trame complète | 105 o / 118 o |
| Taille maximale en SF9 | 115 o, soit **10 o de marge** |
| Temps d'émission | 0,636 s (143 symboles de charge utile) |

- La position GNSS est dans l'en-tête : elle n'est pas répétée dans le bloc capteurs.
- Une source en panne n'empêche pas l'envoi : ses champs prennent une valeur réservée « non disponible » (`0x8000`, `0xFFFF`, `0x80000000`, `0xFFFFFFFF` ou `0xFF` selon le type).

### 5.2 STAT v2 — FPort 8, SF10 (lien robuste : position et statistiques)

C'est STAT sans le bloc de mesure de distance, sans autre compactage (`lorawan_stat_payload.h`).

| Octets | Champ | Type | Taille | Unité | Remarque |
|---|---|---|---|---|---|
| 0–3 | tx_uscount | uint32 | 4 | µs | compteur du SX1302 à l'émission |
| 4–7 | tx_trigcount | uint32 | 4 | µs | compteur au dernier PPS (0 avec le WM1302 en `ENABLE_GPS=0`) |
| 8 | status | uint8 | 1 | bits | bit 7 : fix GNSS |
| 9 | txpower | uint8 | 1 | dBm | |
| 10–13 | uptime | uint32 | 4 | s | temps depuis le démarrage |
| 14–17 | localtime | uint32 | 4 | s (epoch) | |
| 18–31 | rx, rx_bad_crc, rx_friends, rx_bad_mic, rx_replay, tx, tx_repeat | 7 × uint16 | 14 | trames | `rx_replay` n'est jamais incrémenté |
| 32–34 | latitude | 24 bits | 3 | `pack_coord.c` | précision ≈ 300 m |
| 35–37 | longitude | 24 bits | 3 | `pack_coord.c` | précision ≈ 600 m |
| 38–39 | altitude | uint16 | 2 | m | |
| 40 | vbat | uint8 | 1 | — | toujours 0 (non implémenté) |
| 41 | ts | uint8 | 1 | — | toujours 0 (non implémenté) |

| Synthèse | |
|---|---|
| Contenu utile / trame complète | 42 o / 55 o |
| Taille maximale en SF10 | 51 o, soit **9 o de marge** |
| Temps d'émission | 0,657 s (environ 1,4 s en SF11) |

- La précision de 300 × 600 m est une limite acceptée : la position précise passe par TELEMETRY v2 et APRS (Design file, 3.2).
- ⚠️ **Point ouvert** : sans fix, la position vaut 0,0. Pour une trame dont le rôle est de localiser le ballon, il vaudrait mieux envoyer la **dernière position connue avec son âge**.

---

## 6. Cycle d'émission et temps d'émission (production)

Un message toutes les 60 s, dans cet ordre (cycle de 6 messages, soit 6 minutes) :

| # | Message | FPort | Bande | SF | Contenu utile | Trame | Maximum | Conforme | Temps d'émission | Par heure |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | TELEMETRY v2 | 7 | LoRaWAN | 9 | 105 o | 118 o | 115 o | ✅ | 0,636 s | 6,36 s |
| 2 | APRS LoRaWAN | 14 | LoRaWAN | 10 | ≈ 98 o *(estimation)* | 111 o | 51 o | ⚠️ non, limite acceptée | 1,108 s | 11,08 s |
| 3 | APRS AX.25 | — | 869,525 MHz | 11 (CR 4/8) | ≈ 95 o *(estimation)* | 95 o | 255 o | ✅ | 3,215 s | 32,15 s |
| 4 | TELEMETRY v2 | 7 | LoRaWAN | 9 | 105 o | 118 o | 115 o | ✅ | 0,636 s | 6,36 s |
| 5 | EWSS | 17 | LoRaWAN | 10 | 16 o | 29 o | 51 o | ✅ | 0,412 s | 4,12 s |
| 6 | STAT v2 | 8 | LoRaWAN | 10 | 42 o | 55 o | 51 o | ✅ | 0,657 s | 6,57 s |

| Sous-bande | Temps d'émission | Limite | Occupation |
|---|---|---|---|
| g (865–868 MHz, 1 %) | 21,56 s/h | 36 s/h | 60 % ✅ |
| g1 (868,0–868,6 MHz, 1 %) | 12,93 s/h | 36 s/h | 36 % ✅ |
| g3 (869,4–869,65 MHz, 10 %) | 32,15 s/h | 360 s/h | 9 % ✅ |

- **Total LoRaWAN** : 34,5 s par heure. Même si toutes ces trames tombaient dans une seule sous-bande, on resterait sous 36 s/h. La réserve n'est que de 1,5 s : tout ajout au cycle doit être recalculé.
- **APRS LoRaWAN** : son texte de 96 à 99 octets (indicatif, position, commentaire, EUI de la passerelle) dépasse les **51 octets autorisés en SF10**. **L'équipe a décidé de le laisser tel quel (28/12)**. Un serveur réseau peut donc le rejeter, et il occupe environ 11 s d'émission par heure. Pour mémoire, les solutions écartées étaient : l'émettre en SF9 (115 o autorisés, 0,6 s), passer au format APRS compressé, ou le retirer du cycle.
- **APRS AX.25** : la balise part avec le mot de synchronisation de TinyGS (0x12), en clair.
- Le temps d'émission est calculé avec la formule de Semtech : en-tête explicite, CRC activé, optimisation bas débit (LDRO) en SF11 et SF12 à 125 kHz. La réglementation est expliquée dans [Budget_Liaison.md](Budget_Liaison.md), § 2.

---

## 7. Organisation de la collecte

```
 Sources (mesurées toutes les 10 s)       Collecteur (carte ThingSAT)                Sorties
 GNSS XA1110 (I2C) ───────────────►  data_hub : dernier lot de chaque     ──► TELEMETRY v2 (bloc capteurs),
 BME680, MPU6050, MCP9808 (I2C) ───►  source, avec sa validité et son âge        une trame toutes les 60 s
 PEPS (UART 1) ────────────────────►                                        ──► Raspberry Pi Zero (UART 0)
                                                                                 → journal sur la carte SD (à définir)
```

- **Radio** : à chaque trame, le dernier lot de chaque source, avec sa validité et son âge.
- **Carte SD** : chaque échantillon, horodaté. Le format (binaire ou texte) et les fréquences sont à définir avec le protocole de la Raspberry Pi.

---

## 8. Points à valider

1. **Lien avec la Raspberry Pi** : protocole, format du journal (binaire ou texte) et fréquences d'enregistrement. Ce sont les hypothèses du § 4 ([docs/modeles/Protocole_RaspberryPi.md](docs/modeles/Protocole_RaspberryPi.md)).
2. **PEPS** : la tension du shunt, les puissances et les états ne sont pas envoyés dans les lignes `TM`. Il faut aussi corriger la lecture de la température, et décider d'un éventuel passage aux registres natifs de 16 bits ([docs/07_Reste_a_faire_Tim_Theo.md](docs/07_Reste_a_faire_Tim_Theo.md), § 1).
3. **STAT v2** : envoyer la dernière position connue et son âge au lieu de 0,0.
4. **Usage des 10 octets restants** de TELEMETRY v2, par exemple le minimum et le maximum de l'accélération.
