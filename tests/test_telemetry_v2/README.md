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

### 3. Compiler sur une seule fréquence

Par défaut, la carte change de canal à chaque trame (8 canaux, de 867,1 à 868,5 MHz), comme en vol. Un seul décodeur SDR ne suit qu'un seul canal, donc on fixe la fréquence pour ce test :

```bash
make BOARD=nucleo-l432kc-protoseed ENABLE_GPS=0 SIM_TX_FREQ_HZ=869525000 -j 8 flash
```

La bande 869,4–869,65 MHz autorise 10 % de temps d'émission ; ce test en utilise environ 1,1 %. Chaque ligne `TLMV2` ou `STATV2` affiche aussi la fréquence (`freq=…`).

### 4. Lancer la réception, puis la carte

Dans le terminal 1, le SDR (le décodeur SF9 et le décodeur SF10 tournent en parallèle) :

```bash
cd apps/basic_mission/decoder/tools
# NI USRP-2900 / B200 (pilotage direct par gr-uhd, gr-osmosdr inutile) : antenne sur le port RX2
# gain RX de 0 à 76 dB ; commence à 30 dB à 2–5 m, monte si rien n'est reçu
python3 sdr_rx_lora.py --freq 869525000 --args "uhd,type=b200" --samp-rate 1e6 --gain 30 --out ~/sdr_rx.txt
#   HackRF    : --args "hackrf=0" --samp-rate 2e6 --gain 20
#   PlutoSDR  : --args "soapy=0,driver=plutosdr" --samp-rate 1e6 --gain 40
#   ajoute --record ~/iq.cf32 pour garder l'IQ brute (à rejouer avec --file)
```

Dans le terminal 2, la console de la carte, puis le bouton RESET pour démarrer à FCnt 0 :

```bash
tio -b 115200 --log --log-file ~/board.txt /dev/ttyACM0
```

Chaque trame reçue s'affiche sous la forme `SDR t=… sf=9 freq=869525000 crc=1 len=118 phy=40…`. Laisse tourner le vol simulé en entier (environ 20 minutes).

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
| Duty cycle | temps d'émission / durée | < 10 % à 869,525 MHz (< 1 % de 867 à 868,6 MHz) |

`RESULT : PASS` (code de retour 0) signifie que tous les KPI sont atteints.

### 6. Marge de liaison (facultatif)

Par câble, augmente l'atténuation de 5 dB en 5 dB, avec une session de 10 minutes à chaque palier, jusqu'à ce que le PER dépasse 10 %. La marge vaut l'atténuation à ce point moins les pertes réelles attendues. À 35 km et 868 MHz, l'affaiblissement en espace libre est d'environ **122 dB**. À la réception, compte ≈ -130 dBm en SF9 et ≈ -133 dBm en SF10 pour un SX1302 ; un SDR sans LNA est 10 à 15 dB moins sensible. Pour la station sol, prévois donc un LNA et un filtre 868 MHz.
