# Test : transmission de TELEMETRY v2 et STAT v2 avec des données simulées

Ce test vérifie toute la chaîne **trame → chiffrement → radio → décodage**, sans aucun capteur. Seuls la carte Nucleo et la passerelle WM1302 sont nécessaires.

Toutes les sources sont **simulées** et passent par le vrai code de la mission (`apps/basic_mission`) :

| Source | Simulation |
|---|---| 
| GNSS | phrases NMEA (GGA, RMC, VTG, GSA) envoyées au vrai parseur `parse_nmea()` |
| BME680 | température, pression et humidité d'une atmosphère standard |
| MPU6050 | accélération et vitesse angulaire d'un ballon qui oscille et tourne |
| MCP9808 | température de la carte |
| PEPS | `data_hub_update_peps_test()` (format convenu de 30 octets) |
| Plan de vol | `flight_plan_update()` avec les échantillons simulés |

**Vol simulé** : 10 min au sol, montée à 5 m/s jusqu'à environ 36 km, éclatement, descente à 10 m/s, puis atterrissage, soit environ 3 h 10 de vol. Le temps est accéléré `SIM_SPEEDUP` fois : avec la valeur par défaut (10), le test dure **environ 19 minutes**.

**Trames émises**, une par minute, dans cet ordre : TELEMETRY v2 (FPort 7, SF9), TELEMETRY v2, STAT v2 (FPort 8, SF10), et ainsi de suite. Chaque trame est aussi affichée sur la console (`TLMV2 …` ou `STATV2 …`).

## Sommaire

**Selon ce que tu veux faire** :
- **Première installation sur Ubuntu** : [Récupérer le code](#récupérer-le-code-machine-ubuntu), puis, pour les essais radio, [installer GNU Radio et le SDR](#1-installation-machine-ubuntu-une-seule-fois).
- **Compiler l'application et lire la console de la carte** : [Compiler et flasher](#compiler-et-flasher), [Enregistrer la console](#enregistrer-la-console), [Décoder](#décoder), [Critères de réussite](#critères-de-réussite).
- **Faire un essai radio avec le SDR** : [Test radio](#test-radio-over-the-air-avec-un-sdr-et-gnu-radio), sections 2 à 5.
- **Essayer le vrai firmware de mission** : [section 7](#7-firmware-de-mission-réel-appsbasic_mission).
- **Faire la démo de 3 minutes** : [Guide pas à pas](#guide-pas-à-pas--démo-de-3-minutes). Le principe de la démo est à la [section 8](#8-démo-accélérée-3-minutes).

**Toutes les sections** :
1. [Récupérer le code (machine Ubuntu)](#récupérer-le-code-machine-ubuntu)
2. [Compiler et flasher](#compiler-et-flasher) · [Enregistrer la console](#enregistrer-la-console) · [Décoder](#décoder) · [Critères de réussite](#critères-de-réussite)
3. [Test radio avec un SDR et GNU Radio](#test-radio-over-the-air-avec-un-sdr-et-gnu-radio) : [1. Installation](#1-installation-machine-ubuntu-une-seule-fois) · [2. Précautions](#2-précautions) · [3. Compiler](#3-compiler--saut-de-fréquence-comme-en-vol) · [4. Réception](#4-lancer-la-réception-puis-la-carte) · [5. KPI](#5-calculer-les-kpi) · [6. Marge de liaison](#6-marge-de-liaison-facultatif) · [7. Firmware de mission](#7-firmware-de-mission-réel-appsbasic_mission) · [8. Démo accélérée](#8-démo-accélérée-3-minutes)
4. [Guide pas à pas : démo de 3 minutes](#guide-pas-à-pas--démo-de-3-minutes) : [A. Matériel](#a-matériel) · [B. La veille](#b-la-veille-ou-au-moins-1-h-avant) · [C. Mise en place](#c-mise-en-place-5-minutes-avant) · [D. Lancement](#d-lancement--appuyer-sur-reset) · [E. Bilan](#e-après-la-démo--bilan) · [F. Recommencer](#f-recommencer) · [G. Dépannage](#g-dépannage-rapide)

## Récupérer le code (machine Ubuntu)

Les Makefiles cherchent RIOT dans `~/thingsat_dev/RIOT`.

```bash
# Git et chaîne de compilation ARM
sudo apt update
sudo apt install -y git build-essential python3 python3-serial unzip \
     gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-arm-none-eabi

mkdir -p ~/thingsat_dev && cd ~/thingsat_dev

# RIOT, à la même version que l'équipe
git clone https://github.com/RIOT-OS/RIOT.git
git -C RIOT checkout 41a31

# Ce dépôt, sur la branche add_data_handling
git clone -b add_data_handling https://github.com/Timplasma/riot_modules_ce26.git
cd riot_modules_ce26
git log --oneline -1
```

Si `git checkout 41a31` échoue, récupère le numéro exact de la version de RIOT de l'équipe avec `git -C ~/thingsat_dev/RIOT rev-parse HEAD` sur une machine qui compile déjà.

Pour commiter depuis cette machine, configure ton identité dans le dépôt (pour pousser, GitHub demande un *personal access token* à la place du mot de passe) :

```bash
git config user.name "<ton nom GitHub>"
git config user.email "<ton email>"
```

Pour récupérer les nouvelles modifications par la suite :

```bash
cd ~/thingsat_dev/riot_modules_ce26 && git pull
```

## Compiler et flasher

```bash
cd tests/test_telemetry_v2
gmake BOARD=nucleo-l432kc-protoseed ENABLE_GPS=0 -j 8 flash
```

Options utiles :

| Option | Défaut | Rôle |
|---|---|---|
| `SIM_SPEEDUP` | 10 | facteur d'accélération du temps simulé |
| `MISSION_TELEMETRY_SF` / `MISSION_STAT_SF` | 9 / 10 | SF des trames |
| `PERIODIC_CALLBACK_IN_SEC` | 60 | une trame par minute (environ 0,9 % de temps d'émission en SF9) |
| `SIM_SENSOR_FAULTS` | 0 | `1` : capteurs en panne simulés, pour vérifier les valeurs « non disponible » (voir Critères de réussite) |

`ENABLE_GPS=0` est obligatoire avec le WM1302 (SX1302), qui ne gère pas le fine timestamp.

## Enregistrer la console

```bash
tio -b 115200 --log --log-file ~/sim.txt /dev/ttyACM0
```

Laisse tourner environ 20 minutes, puis quitte avec Ctrl+T puis Q.

## Décoder

```bash
node ../../apps/basic_mission/decoder/tools/decode_frame.js --log ~/sim.txt \
     --nwkskey BABECAFE12345678BABECAFE12345678 --appskey CAFEBABE12345678CAFEBABE12345678
```

Ce sont les clés de dev de `endpoints_dev.inc`.

La carte reçoit aussi ses propres trames : l'hexadécimal d'un paquet reçu se décode avec `--phy <hex>` et les mêmes clés.

## Critères de réussite

- Au démarrage : `INFO: Gateway is started`, puis `INFO: endpoint with devaddr=… defined for SX130x EUI (…)`.
- Pour **chaque** trame : `RADIO  MIC OK - decrypted PHYPayload == frm (OK)`.
- TELEMETRY v2 : `FRMPayload=105 o`, avec PEPS, BME, IMU et MCP marqués `ok` au décodage.
- L'altitude dépasse **32 767 m** (vers 36 km) sans être bloquée.
- Le plan de vol passe par `GROUND_INIT`, `THINGSAT_CONFIG`, `PEPS_CONFIG`, `PRELAUNCH_NOMINAL`, `ASCENT`, puis `DESCENT` (passivation après 1 h de vol au-dessus de 20 km), et enfin `LANDING`.
- STAT v2 : `FRMPayload=42 o`, avec la position GNSS.
- Avec `SIM_SENSOR_FAULTS=1` : le MCP9808 est absent pendant tout le test et le MPU6050 tombe en panne 2 minutes sur 5. Au décodage, `status.mcp` vaut `never_received` ; `status.imu` passe à `error`, avec les champs IMU à `null` et `age_imu_s` qui augmente, puis revient à `ok`. Les autres capteurs et la trame ne sont pas affectés.

## Test radio (over the air) avec un SDR et GNU Radio

La carte émet, un SDR reçoit et démodule avec [gr-lora_sdr](https://github.com/tapparelj/gr-lora_sdr), puis `ota_kpi.js` compare ce qui a été **émis** (console de la carte) à ce qui a été **reçu** (SDR).

```
Nucleo + WM1302 ──(air ou câble + atténuateurs)──► SDR ──► sdr_rx_lora.py ──► sdr_rx.txt ─┐
      │ console (TLMV2 / STATV2)                                                           ├─► ota_kpi.js ─► PER, intégrité
      └────────────────────────────────────────────────────────────────────► board.txt ────┘
```

### 1. Installation (machine Ubuntu, une seule fois)

```bash
sudo apt install -y gnuradio gnuradio-dev gr-osmosdr cmake git g++ libvolk-dev \
     pybind11-dev libboost-all-dev libspdlog-dev nodejs tio
git clone https://github.com/tapparelj/gr-lora_sdr.git
cd gr-lora_sdr && mkdir build && cd build
cmake .. -DCMAKE_INSTALL_PREFIX=/usr && make -j$(nproc) && sudo make install && sudo ldconfig
python3 -c "from gnuradio import lora_sdr; print('gr-lora_sdr OK')"
```

Paquets selon le SDR : `uhd-host` (USRP, puis `sudo uhd_images_downloader`), `hackrf`, `soapysdr-module-*` (Pluto, Lime). Vérifie que le SDR est vu avec `hackrf_info`, `uhd_find_devices` ou `SoapySDRUtil --find`.

**NI USRP-2900** (même matériel qu'un Ettus B200, 70 MHz – 6 GHz) : branche-le sur un port **USB 3**, puis :

```bash
sudo apt install -y uhd-host libuhd-dev
sudo uhd_images_downloader                      # images FPGA / firmware du B200
sudo cp "$(find /usr -name uhd-usrp.rules | head -1)" /etc/udev/rules.d/
sudo udevadm control --reload-rules && sudo udevadm trigger
uhd_find_devices                                # doit lister type: b200
uhd_usrp_probe                                  # charge le FPGA et affiche les caractéristiques
```

### 2. Précautions

- **Jamais d'émission sans antenne ou charge 50 Ω** sur le WM1302.
- Liaison par câble : mets **au moins 40 dB d'atténuation** entre la carte (jusqu'à +16 dBm) et l'entrée du SDR (-15 dBm maximum pour un USRP-2900 / B200).
- À l'air libre sur un banc, place la carte à 2–5 m du SDR. Un gain trop fort sature le SDR et fait *perdre* des trames : baisse `--gain` si la réception est mauvaise de près.

### 3. Compiler : saut de fréquence, comme en vol

Par défaut, la carte change de canal à chaque trame et parcourt les 8 canaux du plan de vol : 868,1, 868,3, 868,5, 867,1, 867,3, 867,5, 867,7 et 867,9 MHz. `sdr_rx_lora.py` écoute ces 8 canaux en même temps, donc on teste la configuration de vol :

```bash
make BOARD=nucleo-l432kc-protoseed ENABLE_GPS=0 -j 8 flash
```

Le saut de fréquence répartit le temps d'émission : environ 0,65 % dans la sous-bande g (863–868 MHz, 5 canaux) et 0,42 % dans g1 (868,0–868,6 MHz, 3 canaux), pour une limite de 1 % chacune. Émettre toutes les trames sur un même canal de 868 MHz donnerait 1,1 %, au-dessus de la limite. Chaque ligne `TLMV2` ou `STATV2` affiche la fréquence utilisée (`freq=…`).

Variante sur un seul canal, par exemple pour un diagnostic ou si le PC ne suit pas les 16 décodeurs : compile avec `SIM_TX_FREQ_HZ=869525000` (sous-bande g3, 869,4–869,65 MHz, limite 10 %) et lance le SDR avec `--freq 869525000`.

### 4. Lancer la réception, puis la carte

Dans le terminal 1, le SDR. Le récepteur se règle au milieu du plan (867,8 MHz, entre deux canaux), capture 2 MS/s, extrait les 8 canaux et les décode chacun en SF9 et en SF10, soit 16 décodeurs en parallèle :

```bash
conda activate gnuradio
cd ~/thingsat_dev/riot_modules_ce26/apps/basic_mission/decoder/tools
# NI USRP-2900 / B200 (pilotage direct par gr-uhd) : antenne sur le port RX2
# gain RX de 0 à 76 dB ; commence à 30 dB à 2–5 m, monte si rien n'est reçu
python3 sdr_rx_lora.py --args "uhd,type=b200" --gain 30 --out ~/sdr_rx.txt
#   un seul canal       : ajoute --freq 869525000
#   quelques canaux     : --channels 868.1,868.3,868.5
#   HackRF / PlutoSDR   : --args "hackrf=0" --gain 20  /  --args "soapy=0,driver=plutosdr" --gain 40
#   ajoute --record ~/iq.cf32 pour garder l'IQ brute (à rejouer avec --file, --center et --samp-rate affichés au démarrage)
```

Au démarrage, le script affiche `RX 8 channel(s) 867.100,…,868.500 MHz, SF9,10, sync word 0x34, 16 decoders` puis `SDR centre 867.800 MHz, 2.00 MS/s`.

**Charge processeur** : 16 décodeurs gr-lora_sdr, c'est lourd. Surveille `htop` pendant la réception. Si UHD affiche des `O` (débordements : des échantillons sont perdus) ou si un cœur reste à 100 %, réduis le nombre de décodeurs : `--sf 9` ou `--sf 10` seul, ou moins de canaux avec `--channels`.

Dans le terminal 2, la console de la carte (facultatif), puis le bouton RESET pour démarrer à FCnt 0 :

```bash
tio -b 115200 --log --log-file ~/board.txt /dev/ttyACM0
```

Chaque trame reçue s'affiche sous la forme `SDR t=… sf=9 freq=868100000 crc=1 len=118 phy=40…`, avec le canal sur lequel elle a été reçue. Laisse tourner le vol simulé en entier (environ 20 minutes).

### 5. Calculer les KPI

Toutes les trames reçues sont enregistrées dans le fichier `--out` de `sdr_rx_lora.py` (par défaut `sdr_rx.txt` dans le dossier courant), à raison d'une ligne `SDR …` par trame. Les nouvelles trames sont ajoutées à la fin du fichier : pour une nouvelle session, utilise un autre nom de fichier ou supprime l'ancien. Node se lance sur la machine de réception (`sudo apt install -y nodejs`) ou sur une autre machine, après copie de ce fichier.

```bash
cd ~/thingsat_dev/riot_modules_ce26/apps/basic_mission/decoder/tools
K="--nwkskey BABECAFE12345678BABECAFE12345678 --appskey CAFEBABE12345678CAFEBABE12345678"

# Station de réception seule (pas de console de la carte) : pertes déduites des trous de FCnt
node ota_kpi.js --sdr ~/sdr_rx.txt $K --verbose

# Contenu décodé de toutes les trames reçues
node decode_frame.js --log ~/sdr_rx.txt $K

# Avec en plus la console de la carte : comparaison trame par trame, au bit près
node ota_kpi.js --board ~/board.txt --sdr ~/sdr_rx.txt $K --verbose
```

Sans console, chaque trame augmente le FCnt de 1 : un FCnt manquant est une trame perdue. Les trames émises avant la première trame reçue ou après la dernière ne sont pas visibles. Lance donc le SDR **avant** d'appuyer sur RESET de la carte. Un reset de la carte (FCnt qui repart à 0) ouvre une nouvelle session.

| KPI | Mesure | Objectif sur banc |
|---|---|---|
| PER TELEMETRY v2 (SF9) | trames émises non reçues intactes | ≤ 1 % |
| PER STAT v2 (SF10) | idem | ≤ 1 % |
| Pertes consécutives max | rafale de pertes la plus longue | ≤ 1 |
| MIC OK | trames reçues intactes dont le MIC est vérifié avec les clés | 100 % |
| Contenu | FRMPayload déchiffré et décodé == FRMPayload de la carte | 100 % |
| Erreurs non détectées | trames abîmées qui passent quand même le CRC radio | 0 |
| Taille PHY / ToA | 118 o / 636 ms (SF9), 55 o / 657 ms (SF10) | conforme au budget |
| PER par canal | pertes de chaque canal (en saut de fréquence) | aucun canal mort ni nettement moins bon |
| Duty cycle par sous-bande | temps d'émission / durée, par sous-bande | ≤ 1 % en g (863–868) et g1 (868,0–868,6) ; ≤ 10 % en g3 (869,4–869,65) |

`RESULT : PASS` (code de retour 0) signifie que tous les KPI sont atteints. Le duty cycle n'est jugé que sur un test d'au moins 5 minutes. Sans console, `ota_kpi.js` retrouve le canal d'une trame perdue à partir de son FCnt (canal = FCnt modulo 8 dans l'application de test) : il donne alors le PER par canal et le duty cycle en comptant aussi les trames perdues.

### 6. Marge de liaison (facultatif)

Par câble, augmente l'atténuation de 5 dB en 5 dB, avec une session de 10 minutes à chaque palier, jusqu'à ce que le PER dépasse 10 %. La marge vaut l'atténuation à ce point moins les pertes réelles attendues. À 35 km et 868 MHz, l'affaiblissement en espace libre est d'environ **122 dB**. À la réception, compte ≈ -130 dBm en SF9 et ≈ -133 dBm en SF10 pour un SX1302 ; un SDR sans LNA est 10 à 15 dB moins sensible. Pour la station sol, prévois donc un LNA et un filtre 868 MHz.

### 7. Firmware de mission réel (`apps/basic_mission`)

Même chaîne de réception, mais avec le vrai firmware : vrais capteurs, GNSS XA1110 en I2C, saut de fréquence sur les 8 canaux. Les réglages ci-dessous gardent les SF de vol (SF9 pour TELEMETRY v2, SF10 pour le reste) et une trame par minute, pour rester sous 1 % de temps d'émission par sous-bande :

```bash
cd ~/thingsat_dev/riot_modules_ce26/apps/basic_mission
make clean
make BOARD=nucleo-l432kc-protoseed ENABLE_GPS=0 GPS_I2C_ENABLE=1 STDIO_TARGET=uart0 PEPS_TEST_DATA=1 \
     MISSION_SF=10 MISSION_TELEMETRY_SF=9 MISSION_STAT_SF=10 PERIODIC_CALLBACK_IN_SEC=60 -j 8 flash
```

- **Trames émises** (liste de développement, 8 trames, une par minute) : TELEMETRY v2 ×4, APRS LoRaWAN, APRS AX.25, EWSS et STAT v2. L'APRS AX.25 part sur 868,3 MHz en 250 kHz de largeur et SF7 : le SDR ne le décode pas, ce qui est normal, et il n'utilise pas de FCnt.
- **PEPS** : `PEPS_TEST_DATA=1` envoie des valeurs fictives. Avec le vrai PEPS branché sur l'UART 1 (USART1, broches D4/D5, selon les cavaliers JP3/JP4), remplace-le par `PEPS_TELEMETRY_POLL_ENABLE=1`. Le GNSS doit alors être en I2C (`GPS_I2C_ENABLE=1`), car l'UART 1 est aussi celle du GNSS en mode UART.
- **GNSS** : sans fix (en intérieur), la position vaut 0. Place l'antenne près d'une fenêtre ou dehors, et compte quelques minutes pour le premier fix.
- **Plan de vol** : avec les vraies mesures, la carte reste au sol (`PRELAUNCH_NOMINAL`). C'est normal.

KPI depuis la station de réception seule (la console de la carte n'affiche pas les STAT v2) :

```bash
node ota_kpi.js --sdr ~/sdr_mission.txt $K --verbose
node decode_frame.js --log ~/sdr_mission.txt $K
```

Le PER global (trous de FCnt) est valable. Le PER par type et par canal ne l'est pas, car la liste de la mission ne suit pas le motif de l'application de test : `ota_kpi.js` l'indique.

**Test de panne réelle** : pendant la réception, débranche un capteur, par exemple le MCP9808. Les TELEMETRY v2 suivantes doivent montrer `MCP error`, avec un âge qui augmente, alors que les autres capteurs restent `ok`. Rebranche-le : il est réinitialisé dans les 6 mesures suivantes et repasse à `ok`.

### 8. Démo accélérée (3 minutes)

Tout le plan de vol en 3 minutes, temps accéléré ×51, avec une trame toutes les 15 s :

| Temps réel | Événement |
|---|---|
| 0:00 → 0:11 | au sol : contrôle des capteurs, puis attente du décollage |
| 0:11 | décollage (`TAKEOFF`) |
| 1:30 | **passivation** (1 h de vol et 20 km au-dessus du sol) : une TELEMETRY v2 part aussitôt, sans attendre la période |
| 1:57 | éclatement à 27 km |
| 2:49 | atterrissage (`LANDED`) |
| 3:15 | fin de la démo : la carte n'émet plus (RESET pour recommencer) |

```bash
cd ~/thingsat_dev/riot_modules_ce26/tests/test_telemetry_v2
make clean && make BOARD=nucleo-l432kc-protoseed ENABLE_GPS=0 SIM_DEMO=1 -j 8 flash
```

Lance le SDR (8 canaux) **avant** d'appuyer sur RESET, puis, à la fin :
```bash
node decode_frame.js --log ~/demo_sdr.txt $K      # phase de vol de chaque trame
node ota_kpi.js --sdr ~/demo_sdr.txt $K --verbose
```

- La trame envoyée à la passivation est une TELEMETRY v2 : c'est elle qui porte l'état du plan de vol (phase `DESCENT`, passivation demandée). Sur la console de la carte : `INFO: TELEMETRY v2 sent at once after the passivation`.
- **Temps d'émission** : environ 13 trames et 8,4 s d'émission par démo, réparties sur les 8 canaux. La limite de 1 % s'applique sur une heure glissante, soit 36 s par sous-bande. Cela permet environ 6 démos par heure. C'est pour cela que la carte cesse d'émettre après 3 min 15 s : à une trame toutes les 15 s en continu, on dépasserait la limite (environ 4 % du temps).
- Réglages : `SIM_SPEEDUP`, `SIM_BURST_ALT_M`, `PERIODIC_CALLBACK_IN_SEC` et `SIM_TX_DURATION_S` peuvent être changés sur la ligne `make`. `SIM_TX_ON_PASSIVATION=0` supprime la trame immédiate.

## Guide pas à pas : démo de 3 minutes

Ce guide sert le jour de la démo : les commandes, les actions à faire et la façon de lire ce qui s'affiche. Le principe est décrit au § 8 ci-dessus.

**En une phrase** : la carte rejoue tout un vol (sol, montée, passivation, éclatement, descente, atterrissage) en 3 minutes. Elle émet une trame LoRaWAN chiffrée toutes les 15 s, en changeant de canal à chaque trame. Le SDR écoute les 8 canaux, et la station sol déchiffre et décode chaque trame.

### A. Matériel

- Carte Nucleo + WM1302, **antenne vissée** : jamais d'émission sans antenne.
- USRP-2900, antenne sur le port **RX2**, branché de préférence sur un port USB 3.
- PC Ubuntu avec l'environnement conda `gnuradio` et Node.
- La carte branchée en USB sur ce PC, posée à 2–5 m du USRP.

### B. La veille (ou au moins 1 h avant)

1. Mettre à jour le code et flasher le firmware de démo :
   ```bash
   cd ~/thingsat_dev/riot_modules_ce26 && git pull
   cd tests/test_telemetry_v2
   make clean && make BOARD=nucleo-l432kc-protoseed ENABLE_GPS=0 SIM_DEMO=1 -j 8 flash
   ```
   Le `make clean` est indispensable quand on change d'options : sans lui, une partie du firmware garde les anciens réglages. Le firmware reste ensuite dans la carte : le jour J, un RESET suffit, sans recompiler.
2. Faire une **répétition complète** (étapes C à E). Elle valide toute la chaîne et le réglage du gain.

### C. Mise en place (5 minutes avant)

Ouvrir trois terminaux sur le PC Ubuntu.

**Terminal 1 : réception SDR**
```bash
conda activate gnuradio
cd ~/thingsat_dev/riot_modules_ce26/apps/basic_mission/decoder/tools
rm -f ~/demo_sdr.txt
python3 sdr_rx_lora.py --args "uhd,type=b200" --gain 30 --out ~/demo_sdr.txt
```
Attendre ces deux lignes :
- `RX 8 channel(s) 867.100,…,868.500 MHz, SF9,10, sync word 0x34, 16 decoders` : les 8 canaux sont écoutés, en SF9 et en SF10.
- `SDR keeps up with real time (100 %)`, au bout de 10 s : le PC suit. Si `SDR WARNING: only xx % …` apparaît, voir G.

**Terminal 2 : console de la carte**
```bash
rm -f ~/demo_board.txt
tio -b 115200 --log --log-file ~/demo_board.txt /dev/ttyACM0
```

**Terminal 3 : décodage en direct**
```bash
cd ~/thingsat_dev/riot_modules_ce26/apps/basic_mission/decoder/tools
K="--nwkskey BABECAFE12345678BABECAFE12345678 --appskey CAFEBABE12345678CAFEBABE12345678"
watch -n 5 "node decode_frame.js --log ~/demo_sdr.txt $K | tail -n 10"
```
Toutes les 5 s, ce terminal affiche la dernière trame reçue, déchiffrée et décodée.

### D. Lancement : appuyer sur RESET

Les terminaux 1 et 2 doivent déjà tourner. Appuyer sur le bouton RESET de la Nucleo : la démo commence.

Dans le terminal 2, au démarrage :
- `SIM_SPEEDUP=51 (step 196 ms) burst=27000 m TELEMETRY_SF=9 STAT_SF=10 period=15s` : c'est bien le firmware de démo. Si la ligne affiche `SIM_SPEEDUP=10` ou `period=60s`, la carte n'a pas été compilée avec `SIM_DEMO=1` (voir B).
- `INFO: Gateway is started`, puis `INFO: endpoint with devaddr=… defined for SX130x EUI (…)` : la passerelle est prête et la carte a son identité LoRaWAN (DevAddr).
- `INFO: simulation started`.

Déroulé :

| Temps | Carte (terminal 2) | Réception (terminaux 1 et 3) | À montrer |
|---|---|---|---|
| 0:00 → 0:11 | lignes `SIM … phase=THINGSAT_CONFIG`, événements `SENSOR_CHECK_STARTED`, `SENSORS_READY`, `PEPS_SKIPPED` | pas encore de trame | au sol, le plan de vol contrôle les capteurs avant d'autoriser le vol |
| 0:11 | `event=TAKEOFF`, `phase=ASCENT` | | décollage détecté : +50 m à plus de 2 m/s |
| 0:15 | `TLMV2 … fcnt=0 … freq=868100000` | terminal 1 : `SDR … sf=9 freq=868100000 crc=1 len=118 …` ; terminal 3 : `FCnt=0 … (MIC OK)` et `FLIGHT phase=ASCENT event=TAKEOFF` | la trame émise est reçue et déchiffrée ; `MIC OK` prouve qu'elle n'a pas été abîmée en route (les clés étant publiques, il ne prouve pas à lui seul qu'elle vient de notre carte) |
| 0:15 → 1:30 | une trame toutes les 15 s ; `freq=` change à chaque trame | l'altitude monte d'une trame à l'autre | saut de fréquence sur 8 canaux, comme en vol ; deux TELEMETRY v2 (SF9, 118 o), puis une STAT v2 (SF10, 55 o, position GNSS) |
| 1:30 | `event=PASSIVATION_REQUIRED`, `phase=DESCENT`, puis `INFO: TELEMETRY v2 sent at once after the passivation` | une trame arrive moins d'une seconde après la précédente ; terminal 3 : `FLIGHT phase=DESCENT event=PASSIVATION_REQUIRED` | après 1 h de vol simulé au-dessus de 20 km, la passivation est demandée et le sol est prévenu aussitôt |
| 1:57 | `alt=` atteint son maximum (27 km), puis `vz=` devient négatif | | éclatement du ballon, début de la descente |
| 2:49 | `event=LANDED`, `phase=LANDING` | trame de 3:00 : `FLIGHT phase=LANDING event=LANDED` | atterrissage détecté : pression > 900 hPa et nacelle immobile |
| 3:15 | dernière trame (FCnt 13), puis `INFO: end of the demo : no more frames (RESET to start again)` | | la carte cesse d'émettre pour respecter la limite de 1 % de temps d'émission |

`event=` indique le **dernier** événement du plan de vol : il reste affiché sur les trames suivantes jusqu'au prochain événement.

### E. Après la démo : bilan

Arrêter la réception (Ctrl+C dans le terminal 1), la console (Ctrl+T puis Q dans le terminal 2) et `watch` (Ctrl+C dans le terminal 3). Puis, dans le terminal 3 :

```bash
node decode_frame.js --log ~/demo_sdr.txt $K | grep -E "^#|FLIGHT"     # une ligne par trame, avec la phase de vol
node ota_kpi.js --board ~/demo_board.txt --sdr ~/demo_sdr.txt $K --verbose
```

Lecture de `ota_kpi.js` :

| Ligne | Signification |
|---|---|
| `Board : 14 frame(s) sent …` | la carte a émis 14 trames (FCnt 0 à 13) |
| `SDR : … bit-exact, … ours but corrupted …` | trames reçues ; `bit-exact` : identiques au bit près à celles émises |
| `LOST … fcnt=… freq=…` | trame émise, mais pas reçue |
| `CORRUPTED … crc=0 …` | trame reçue abîmée : le CRC radio l'a rejetée et elle compte comme perdue. La protection fonctionne : aucune donnée fausse n'est acceptée |
| `RESULT : PASS` ou `FAIL` | tous les objectifs atteints, ou au moins un manqué |

**La démo est réussie si** :
- les 14 trames sont émises (terminal 2) ;
- la trame de passivation (FCnt 6) est reçue, avec `PASSIVATION_REQUIRED` ;
- les phases `ASCENT`, `DESCENT` et `LANDING` sont vues au sol ;
- toutes nos trames reçues ont `MIC OK`, et aucune trame abîmée n'est acceptée.

Sur 14 trames, une seule perte représente 7 % et donne `FAIL`, car l'objectif est de 1 % de pertes au plus. Ce n'est pas un échec de la démo : le taux de pertes se mesure sur le test complet de 19 minutes (§ 4 et 5). Lors de la démo d'essai du 16/12, 12 trames sur 14 ont été reçues : les 2 perdues étaient des STAT v2 abîmées, rejetées par le CRC. Si des trames se perdent pendant la répétition, baisser le gain à 20 ou éloigner la carte.

### F. Recommencer

- Attendre **au moins 10 minutes** entre deux démos : la limite de 1 % de temps d'émission se compte sur une heure, ce qui permet 6 démos par heure au plus.
- Supprimer les anciens fichiers (`rm -f ~/demo_sdr.txt ~/demo_board.txt`), car `sdr_rx_lora.py` ajoute les trames à la fin d'un fichier existant.
- Relancer les terminaux 1, 2 et 3, puis appuyer sur RESET.

### G. Dépannage rapide

| Symptôme | Cause probable | Action |
|---|---|---|
| Terminal 2 : `SIM_SPEEDUP=10` ou `period=60s` | firmware de test normal, pas celui de la démo | `make clean`, puis recompiler avec `SIM_DEMO=1` (B) |
| Terminal 2 : `ERROR: no endpoint …` | l'EUI de cette carte n'est pas dans `endpoints_dev.inc` | utiliser la carte habituelle |
| `Permission denied` ou `device busy` sur `/dev/ttyACM0` | droits manquants, ou un autre `tio` déjà ouvert | `sudo usermod -aG dialout $USER` puis se reconnecter ; fermer l'autre `tio` |
| Des lignes `TLMV2` s'affichent, mais aucune ligne `SDR` | antenne, gain ou firmware | antenne du USRP sur RX2 ; `freq=` des lignes `TLMV2` entre 867,1 et 868,5 MHz ; essayer `--gain 40` |
| Nos trames arrivent avec `crc=0` ou `MIC KO` | signal trop fort (saturation) ou brouillage | `--gain 20`, ou carte à 3–5 m |
| Terminal 3 : `MIC KO : other device or corrupted` avec une autre DevAddr | un autre appareil LoRaWAN à proximité | sans effet : ce n'est pas notre carte (notre DevAddr est affichée au démarrage dans le terminal 2) |
| `SDR WARNING: only xx % of real time processed`, ou beaucoup de `O` | le PC ne suit pas les 16 décodeurs | fermer les autres programmes, USRP sur USB 3 ; en dernier recours `--sf 9` (les STAT v2, en SF10, ne sont alors plus reçues) |
| Plus aucune trame après 3:15 | fin normale de la démo | RESET pour recommencer (F) |
