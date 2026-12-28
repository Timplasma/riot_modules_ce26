# Plan de tests et rapport de tests : charge utile UNANO

*Mis à jour le 2026-12-16. Chaque essai fait l'objet d'une ligne dans le rapport (§ 3), avec sa date, ses résultats chiffrés et ses fichiers de journal.*

## 1. Indicateurs (KPI)

Calculés par `apps/basic_mission/decoder/tools/ota_kpi.js`, à partir de la console de la carte (`--board`, comparaison trame par trame) ou à partir de la station de réception seule (pertes déduites des trous de FCnt).

| KPI | Définition | Objectif sur banc |
|---|---|---|
| PER TELEMETRY v2 (SF9) | part des trames émises qui ne sont pas reçues intactes | ≤ 1 % |
| PER STAT v2 (SF10) | idem | ≤ 1 % |
| PER par canal | idem, pour chacun des 8 canaux | aucun canal nettement moins bon que les autres |
| Pertes consécutives | plus longue suite de trames perdues | ≤ 1 |
| MIC | trames intactes dont la signature est vérifiée avec les clés | 100 % |
| Contenu | données déchiffrées et décodées identiques à celles émises par la carte | 100 % |
| Erreurs non détectées | trames abîmées acceptées quand même par le contrôle radio (CRC) | 0 |
| Tailles et temps d'émission | 118 octets et 636 ms en SF9 ; 55 octets et 657 ms en SF10 | conformes au budget |
| Temps d'émission par sous-bande | temps d'émission rapporté à la durée, par sous-bande EU868 (jugé sur 5 minutes ou plus) | ≤ 1 % (sous-bandes g et g1) ; ≤ 10 % (g3) |

`RESULT : PASS` signifie que tous les indicateurs sont atteints.

## 2. Plan de tests

| # | Essai | Procédure | Critère de réussite |
|---|---|---|---|
| T1 | Outils de décodage et de KPI | journaux simulés (pertes, trame abîmée, trame étrangère, saut de fréquence) | les outils classent chaque cas correctement |
| T2 | Compilation de l'application de test | `tests/test_telemetry_v2` sur Ubuntu | compilation sans erreur |
| T3 | Radio sur un seul canal | README de `tests/test_telemetry_v2`, § 3–5, avec `SIM_TX_FREQ_HZ=869525000` | KPI au vert |
| T4 | Radio sur 8 canaux, en saut de fréquence (19 min) | même README, § 3–5 | KPI au vert ; trames reçues sur les 8 canaux ; le SDR tient le temps réel |
| T5 | Démo accélérée de 3 minutes | même README, § 8 (`SIM_DEMO=1`) | passivation vers 1:30 avec une trame immédiate ; atterrissage avant 3:00 ; plus d'émission après 3:15 ; KPI d'intégrité au vert |
| T6 | Pannes de capteurs simulées | `SIM_SENSOR_FAULTS=1` | MCP `never_received` ; IMU `error` puis `ok` ; autres capteurs `ok` ; trames toujours émises |
| T7 | Firmware de mission, vrais capteurs | même README, § 7 | FPorts 7, 8, 14 et 17 reçus ; capteurs `ok` ; position une fois le fix obtenu ; PER global ≤ 1 % |
| T8 | Panne réelle d'un capteur | pendant T7, débrancher puis rebrancher le MCP9808 | `error`, avec un âge qui augmente, puis `ok` après le rebranchement ; les autres sources ne sont pas touchées |
| T9 | Compilation des 4 configurations de vol | `PROD` 0 ou 1 × `GPS_I2C_ENABLE` 0 ou 1, dans `apps/basic_mission` | compilation sans erreur ; RAM suffisante |
| T10 | Marge de liaison | câble et atténuateurs, par paliers de 5 dB (README, § 6) | marge connue en SF9 et en SF10, comparée aux 122 dB de pertes à 35 km |
| T11 | Chaîne complète par le serveur réseau | passerelle LoRaWAN, ChirpStack ou TTN, `decoder.js` | trames décodées dans l'application ; aucune trame rejetée après un redémarrage de la carte |
| T12 | PEPS réel sur l'UART 1, passivation en vol | firmware de mission avec `PEPS_TELEMETRY_POLL_ENABLE=1`, une fois la passivation branchée sur le plan de vol ([07_Reste_a_faire_Tim_Theo.md](07_Reste_a_faire_Tim_Theo.md), § 3). Les commandes seules sont déjà validées par les tests de Théo (`tests/test_peps_*`) | PEPS `ok` dans le bloc capteurs ; sur `PASSIVATION_REQUIRED`, `STATE PASSIVATED` pour les 3 cibles et `passivation_executed` à vrai dans TELEMETRY v2 |
| T13 | Plan de vol sur PC | `tests/flight_plan`, `make test` | tous les scénarios réussis |
| T14 | Balise APRS AX.25 de production (mot de synchronisation TinyGS) | firmware de mission avec `PROD=1` et une carte présente dans le fichier d'identité ; SDR : `sdr_rx_lora.py --freq 869525000 --sf 11 --sync-word 0x12` | balise reçue avec le mot 0x12 toutes les 6 minutes ; si possible, confirmée par une station TinyGS ou un module LoRa réglé sur 0x12 |

## 3. Rapport de tests

| Date | Essai | Configuration | Résultats | Verdict |
|---|---|---|---|---|
| 2026-12-15 | T1 | 30 trames simulées, clés de développement | Avec la console : pertes, trame abîmée et trame étrangère bien classées → `FAIL` attendu ; sans erreur → `PASS`. Sans console (réception seule) : mêmes pertes trouvées. | réussi |
| 2026-12-15 | T2 | Ubuntu, RIOT 41a31 | Erreurs corrigées : déclaration de `gps_restart`, `M_PI`, fonctions inutilisées | réussi |
| 2026-12-15 | T3 | 869,525 MHz, USRP-2900, gain 30 dB, 2 à 5 m | 3 trames reçues (FCnt 1 à 3), MIC OK, contenu cohérent (altitudes 3265, 6315 et 9365 m), PER 0 % sur la fenêtre observée. FCnt 0 avait été émise avant le démarrage du SDR. | réussi |
| 2026-12-16 | T1 | journaux simulés avec saut de fréquence | Pertes attribuées au bon canal, temps d'émission par sous-bande : 0,65 % (g) et 0,42 % (g1) | réussi |
| 2026-12-16 | T4 | 8 canaux, centre 867,8 MHz, 2 MS/s, 16 décodeurs | Réception validée sur les 8 canaux. Le premier essai sans réception venait d'un firmware compilé avec une mauvaise commande. | réussi (KPI détaillés à reporter) |
| 2026-12-16 | T5 | `SIM_DEMO=1`, 8 canaux, gain 30 dB | 14 trames. TELEMETRY v2 : 10 sur 10 (PER 0 %). **STAT v2 : 2 sur 4** (FCnt 8 sur 868,1 MHz et FCnt 11 sur 867,1 MHz rejetées par le CRC, MIC faux). Aucune trame corrompue acceptée. Passivation à 1:30,7, trame immédiate 0,74 s après la précédente (phase `DESCENT`, `PASSIVATION_REQUIRED`) ; atterrissage (`LANDED`) entre 2:30 et 3:00 ; plus d'émission après 3:15. 1 débordement du USRP en 6 min. | déroulé et intégrité réussis ; **PER STAT v2 non atteint** (enquête ci-dessous) |
| — | T6 à T14 | — | — | à faire |

### Enquête en cours : STAT v2 perdues pendant T5

2 STAT v2 abîmées sur 4, dans un échantillon trop petit pour conclure. Pistes :
- un débordement du USRP, qui peut expliquer au plus une des deux trames ;
- une saturation du récepteur (gain de 30 dB à 2–5 m) ;
- un autre émetteur LoRaWAN dans le labo.

Prochaine mesure : T4 complet (environ 6 STAT v2), avec `--gain 20`, en enregistrant la console de la carte. Puis `ota_kpi.js --board … --verbose`, qui localise les bits faux de chaque trame abîmée : des bits isolés indiquent du bruit ou de la saturation ; un paquet d'erreurs groupées indique un brouillage ou des échantillons perdus.

## 4. Conservation des résultats

Pour chaque essai, garder dans un dossier daté : la console de la carte (`board.txt`), les trames reçues (`sdr_rx.txt`), la sortie de `ota_kpi.js`, la ligne `make` utilisée et le commit git du firmware.
