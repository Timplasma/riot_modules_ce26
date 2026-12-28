# Passation : reprendre la charge utile UNANO

*Mise à jour : 2026-12-28. À lire en premier. Ce document dit où en est le projet, ce qu'il faut récupérer, comment se mettre en route, et ce qui reste à faire.*

## 1. Le projet en bref

- **Objectif** : la charge utile du ballon UNANO, lancé depuis la base de ballons du CNES d'**Aire-sur-l'Adour** (France). Elle mesure (GNSS, pression, température, accélération, énergie du PEPS), applique un plan de vol (décollage, passivation, atterrissage) et transmet tout au sol par radio.
- **Matériel** :
  - carte ThingSAT : STM32L432KC, Nucleo `nucleo-l432kc-protoseed` ;
  - passerelle LoRa WM1302 (SX1302), en SPI ;
  - capteurs en I2C : BME680, MPU6050, MCP9808 et GNSS XA1110 ;
  - PEPS (énergie) sur l'UART 1 ;
  - Raspberry Pi Zero (carte SD) sur l'UART 0.
- **Logiciel** : RIOT OS, application `apps/basic_mission`, héritée de ThingSAT.
- **Radio** :
  - LoRaWAN EU868 sur 8 canaux : TELEMETRY v2 en SF9, STAT v2 en SF10 ;
  - balise APRS AX.25 à 869,525 MHz pour le réseau TinyGS.

**Où en est-on (28/12)** :
- la chaîne radio fonctionne de bout en bout, de la carte au SDR et au décodage, sur les 8 canaux ;
- la démo de 3 minutes rejoue tout le plan de vol ;
- il manque surtout l'exécution de la passivation en vol (§ 7) et l'essai de la réception par une passerelle et un serveur réseau.

## 2. Par où commencer

À lire dans cet ordre (environ une demi-journée) :
1. ce document ;
2. [07_Reste_a_faire_Tim_Theo.md](07_Reste_a_faire_Tim_Theo.md) : ce que Tim (plan de vol) et Théo (PEPS) ont fait et doivent encore ajouter ;
3. [08_Glossaire.md](08_Glossaire.md), à garder ouvert : il explique tous les sigles (ABP, MIC, FCnt, SF, PIRE…) ;
4. [README.md](README.md) : le sommaire de la documentation ;
5. [../Design_file.md](../Design_file.md) : le *pourquoi* de chaque choix, avec les chiffres ;
6. [01_ICD_trames.md](01_ICD_trames.md) et [02_Firmware_mission.md](02_Firmware_mission.md) : le format des trames et le firmware ;
7. [../tests/test_telemetry_v2/README.md](../tests/test_telemetry_v2/README.md) : compilation, essais radio et démo, pas à pas.

Les budgets sont à la racine du dépôt :
- [../Budget_Liaison.md](../Budget_Liaison.md) et `Budget_Liaison.xlsx` : réglementation, choix des SF, puissance, portée ;
- [../Budget_Donnees.md](../Budget_Donnees.md) et `Budget_Donnees_v2.xlsx` : volume des données.

## 3. À récupérer auprès de l'équipe

| Quoi | Auprès de qui | Remarque |
|---|---|---|
| Droits d'écriture sur le dépôt `Timplasma/riot_modules_ce26` | Tim | Travailler sur la branche `add_data_handling` tant qu'elle n'est pas fusionnée dans `main`, puis sur `main` |
| Carte Nucleo + WM1302 + capteurs, antenne 868 MHz, antenne GNSS | équipe | **ne jamais émettre sans antenne** (ni charge de 50 Ω) |
| Module PEPS et son câble (UART 1, cavaliers JP3/JP4) | Théo | |
| SDR NI USRP-2900, antenne, câbles et atténuateurs | labo | pour les essais radio seulement |
| Machine Ubuntu du labo, avec l'environnement conda `gnuradio` déjà installé | labo | sinon, réinstaller (§ 4) |

## 4. Se mettre en route (machine Ubuntu)

1. **Code et chaîne de compilation** : suivre la section « Récupérer le code » de [../tests/test_telemetry_v2/README.md](../tests/test_telemetry_v2/README.md).
   - Version de RIOT de l'équipe : `41a31` (hash complet : *à relever sur la machine du labo avec `git -C ~/thingsat_dev/RIOT rev-parse HEAD`*).
   - Les Makefiles cherchent RIOT dans `~/thingsat_dev/RIOT`.
2. **Station SDR** (essais seulement) : GNU Radio 3.10, gr-lora_sdr et gr-uhd dans un environnement conda (README de test, § 1).
   - Pour la reproduire à l'identique : `conda env export > gnuradio_env.yml` sur la machine du labo, puis `conda env create -f gnuradio_env.yml` ailleurs.
   - Ni le firmware ni la réception de vol n'en dépendent : seuls les essais au SDR en ont besoin.
3. **Décodage** : Node.js suffit (`decode_frame.js`, `ota_kpi.js`). Il fonctionne aussi sous Windows.

**Critère de réussite de la prise en main** : refaire **seul** la démo de 3 minutes et le calcul des KPI, en suivant uniquement le guide pas à pas du README de test. S'il faut de l'aide, c'est le guide qu'il faut corriger.

## 5. Pièges connus

| Piège | Effet | Parade |
|---|---|---|
| Changer d'options de compilation sans `make clean` | une partie du firmware garde les anciennes options (c'est ce qui a fait perdre le premier essai sur 8 canaux) | **toujours `make clean`** avant de changer d'options |
| Oublier `ENABLE_GPS=0` | la passerelle WM1302 ne démarre pas correctement (pas d'horodatage fin) | toujours `ENABLE_GPS=0` |
| Lire le PEPS sans `GPS_I2C_ENABLE=1` | l'UART 1 sert aussi au GNSS en mode UART | la compilation s'arrête avec un message ; mettre `GPS_I2C_ENABLE=1` |
| `PROD=1` avec une carte dont l'EUI n'est pas dans le fichier d'identité | `ERROR: no endpoint defined for SX130x EUI` : **rien n'est émis**, ni LoRaWAN ni APRS | voir § 6 |
| Gain du SDR trop fort à 2–5 m | trames abîmées par saturation | commencer à `--gain 20` ou 30 |
| Plusieurs `tio` ouverts sur `/dev/ttyACM0` | `device busy` | un seul terminal sur la console |
| Plusieurs démos à la suite | dépassement de la limite de 1 % de temps d'émission par heure | au moins 10 minutes entre deux démos |

## 6. Firmware de vol

```bash
cd ~/thingsat_dev/riot_modules_ce26/apps/basic_mission
make clean
make BOARD=nucleo-l432kc-protoseed ENABLE_GPS=0 PROD=1 GPS_I2C_ENABLE=1 PEPS_TELEMETRY_POLL_ENABLE=1 \
     ENDPOINTS_INC=<fichier d'identité> -j 8 flash
```

- **Fichier d'identité** : il associe l'EUI du WM1302 à un DevAddr et à ses clés. La carte d'essai du labo est dans `endpoints_dev.inc`, mais **pas** dans `endpoints_prod.inc`, le fichier par défaut avec `PROD=1`. Deux possibilités :
  - compiler avec `ENDPOINTS_INC=endpoints_dev.inc` ;
  - ajouter l'EUI de la carte de vol à `endpoints_prod.inc`.

  Dans les deux cas, déclarer le même DevAddr et les mêmes clés sur le serveur réseau.
- **Vérifier au démarrage**, sur une console de test (`STDIO_TARGET=uart0`), la ligne `INFO: endpoint with devaddr=… defined for SX130x EUI`.
- **Clés** : décision de l'équipe du 28/12, les clés restent telles quelles et elles sont **publiques** ([05_Gestion_cles.md](05_Gestion_cles.md)). Conséquences :
  - n'importe qui peut lire les trames ;
  - un `MIC OK` prouve qu'une trame n'est pas abîmée, mais plus qu'elle vient de notre carte.
- **`PEPS_TELEMETRY_POLL_ENABLE=1`** est nécessaire : c'est lui qui initialise la liaison avec le PEPS, pour la télémétrie et, à terme, pour la passivation.

## 7. Ce qui reste à faire, par priorité

| # | Tâche | Qui | Référence |
|---|---|---|---|
| 1 | **Exécuter la passivation en vol** : appeler une passivation stricte du PEPS sur `PASSIVATION_REQUIRED` | Tim et Théo | [07](07_Reste_a_faire_Tim_Theo.md), § 3 |
| 2 | **Essayer la réception de vol** : passerelle EU868, serveur réseau (ChirpStack en local), `decoder.js`, vérification du compteur désactivée. Jamais faite jusqu'ici ; elle est en cours de vérification pour le site de lancement | charge utile | [04_Segment_sol.md](04_Segment_sol.md) § 2, essai T11 |
| 3 | **Compiler les 4 configurations de vol** (`PROD` 0/1 × `GPS_I2C_ENABLE` 0/1) depuis la fusion du 28/12, et vérifier la RAM | charge utile | essai T9 |
| 4 | **Vérifier la balise APRS AX.25** avec le mot de synchronisation TinyGS (0x12), ajouté le 28/12, jamais émis en vrai | charge utile | essai T14 |
| 5 | Mode dégradé du plan de vol, détection de l'atterrissage, trame immédiate à la passivation | Tim | [07](07_Reste_a_faire_Tim_Theo.md), § 2 |
| 6 | Protocole PEPS : lecture de la température, champs manquants, modèle à remplir | Théo | [07](07_Reste_a_faire_Tim_Theo.md), § 1 |
| 7 | **Protocole avec la Raspberry Pi** (UART 0, carte SD) : rien n'est défini | à désigner | [modeles/Protocole_RaspberryPi.md](modeles/Protocole_RaspberryPi.md) |
| 8 | En-tête de TELEMETRY v2 : l'altitude barométrique, la pression et la température dépendent à tort du MPU6050. C'est une bonne première tâche dans le code | charge utile | `apps/basic_mission/telemetry.c`, [02_Firmware_mission.md](02_Firmware_mission.md) § 6 |
| 9 | Enquête sur les 2 STAT v2 perdues pendant la démo (T4 complet, `--gain 20`) | charge utile | [06_Plan_et_rapport_de_tests.md](06_Plan_et_rapport_de_tests.md) |
| 10 | Station sol de vol : passerelle SX1302, filtre et LNA au mât, antenne sur un point haut | charge utile | [../Budget_Liaison.md](../Budget_Liaison.md) § 7 |
| 11 | Déclarer les émetteurs au CNES : fréquences, puissances, temps d'émission | équipe | [../Budget_Liaison.md](../Budget_Liaison.md) § 2.5 |
| 12 | Essais T6 à T13 du plan de tests | charge utile | [06_Plan_et_rapport_de_tests.md](06_Plan_et_rapport_de_tests.md) |

## 8. Décisions déjà prises (ne pas rouvrir sans l'équipe)

| Date | Décision | Détail |
|---|---|---|
| 2026-12-16 | PEPS sur l'UART 1, Raspberry Pi sur l'UART 0, GNSS en I2C | Design file, 1.1 |
| 2026-12-16 | Saut de fréquence sur les 8 canaux, TELEMETRY v2 en SF9, STAT v2 en SF10 | Design file, 2.1 et 2.3 |
| 2026-12-16 | Capteur en panne : valeurs « non disponible » par champ, sans arrêter les autres mesures | Design file, 5.1 |
| 2026-12-16 | Précision de position de STAT v2 (environ 300 × 600 m) acceptée : la position précise passe par TELEMETRY v2 | Design file, 3.2 |
| 2026-12-17 | Lancement depuis Aire-sur-l'Adour : règles européennes ETSI / CEPT | Budget de liaison, § 2.5 |
| 2026-12-28 | **Clés LoRaWAN inchangées, et publiques** | [05_Gestion_cles.md](05_Gestion_cles.md) |
| 2026-12-28 | **Réglages radio inchangés**, dont 16 dBm en production. C'est conforme si le gain net de l'antenne (gain moins pertes de câble) ne dépasse pas 0 dBi environ : **à justifier avec la fiche de l'antenne** | Budget de liaison, § 5 |
| 2026-12-28 | **APRS LoRaWAN inchangé** : environ 98 o en SF10, au-delà des 51 o du LoRaWAN. C'est une limite acceptée : un serveur réseau peut la rejeter | Budget de liaison, § 2.3 |
| 2026-12-28 | Mot de synchronisation TinyGS (0x12) appliqué à la balise APRS AX.25 | `mission.c`, `loragw_sx1302.c` |

## 9. Règles de travail

- Le module GNSS existant (`modules/gps_uart`) appartient au projet d'origine : le lire par ses fonctions, sans le modifier. En cas de défaut, le signaler.
- Un changement de format de trame met à jour, le même jour, le firmware, `decoder.js` et [01_ICD_trames.md](01_ICD_trames.md).
- Chaque essai ajoute une ligne datée au rapport de tests, avec le commit du firmware et la ligne `make` utilisée.
- Une question de conception tranchée rejoint le [Design file](../Design_file.md) : question, réponse, justification chiffrée, alternatives écartées.
- Aucun mot de passe ni aucune clé nouvelle dans le dépôt : il est public.

## 10. Contacts

| Sujet | Personne |
|---|---|
| Plan de vol, `main.c`, dépôt GitHub | Tim |
| PEPS, protocole UART 1, tests de passivation | Théo |
| Radio, trames TELEMETRY v2 / STAT v2, station sol, interfaces de la charge utile | SenaoTohoua |
