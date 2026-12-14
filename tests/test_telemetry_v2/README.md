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
- TELEMETRY v2 : `FRMPayload=105 o`, avec PEPS, BME, IMU et MCP marqués `valid=true`.
- L'altitude dépasse **32 767 m** (vers 36 km) sans être bloquée.
- Le plan de vol passe par `GROUND_INIT`, `THINGSAT_CONFIG`, `PEPS_CONFIG`, `PRELAUNCH_NOMINAL`, `ASCENT`, puis `DESCENT` (passivation après 1 h de vol au-dessus de 20 km), et enfin `LANDING`.
- STAT v2 : `FRMPayload=42 o`, avec la position GNSS.
