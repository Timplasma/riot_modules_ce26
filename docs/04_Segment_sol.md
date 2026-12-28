# Segment sol et procédure du jour du lancement

*2026-12-16. Partie charge utile. La logistique du lâcher (autorisations, météo, gonflage, récupération) n'est pas traitée ici.*

## 1. Chaînes de réception

```
                    ┌─► passerelles LoRaWAN EU868 ─► serveur réseau (ChirpStack / TTN) ─► decoder.js ─► application
 ballon ── 868 MHz ─┤        (8 canaux, tous les SF)        (ABP, MIC, déchiffrement)
                    ├─► station SDR (USRP-2900 + GNU Radio) ─► sdr_rx_lora.py ─► sdr_rx.txt ─► decode_frame.js / ota_kpi.js
                    └─► réseau TinyGS (869,525 MHz, APRS AX.25)
```

- **Passerelles LoRaWAN** : c'est la chaîne principale. Le plan EU868 standard (868,1, 868,3, 868,5 MHz et 867,1 à 867,9 MHz) est exactement celui de la charge utile. Une passerelle standard reçoit donc toutes les trames, avec 10 à 15 dB de sensibilité de plus que le SDR. **Une deuxième WM1302 sur une Raspberry Pi** est l'option recommandée pour la station sol du vol.
- **Station SDR** : écoute les 8 canaux en même temps. Elle sert au diagnostic, aux indicateurs (KPI) et à l'enregistrement du signal brut. Installation et commandes : `tests/test_telemetry_v2/README.md`, section « Test radio ».
- **TinyGS** : réseau de stations amateurs qui reçoit la trame APRS AX.25 de production (869,525 MHz, SF11, mot de synchronisation 0x12, appliqué depuis le 28/12). Elle n'est pas chiffrée.

**État au 28/12** : seule la chaîne SDR a été essayée. La chaîne passerelle → serveur réseau → `decoder.js` ne l'a jamais été (essai T11), et l'installation de réception sur le site de lancement reste à confirmer. Le firmware ne dépend pas de GNU Radio : le SDR n'est qu'un outil d'essai et de secours.

## 2. Configuration du serveur réseau (ChirpStack ou TTN)

| Réglage | Valeur |
|---|---|
| Région | EU868 |
| Version LoRaWAN | 1.0.x |
| Activation | **ABP** : saisir le DevAddr, la NwkSKey et l'AppSKey de l'entrée du fichier d'identité qui correspond à l'EUI du WM1302 de vol. Ces clés sont publiques (décision du 28/12, [05_Gestion_cles.md](05_Gestion_cles.md)) |
| Compteur de trames | **vérification désactivée**. Option « Disable frame-counter validation » dans ChirpStack, réinitialisation ou souplesse sur les compteurs dans TTN. En ABP, le FCnt repart de 0 à chaque redémarrage de la carte : sans ce réglage, toutes les trames qui suivent un redémarrage en vol seraient rejetées. |
| Trames descendantes | aucune (le ballon n'en attend pas) |
| Décodeur de trames | fonction JavaScript personnalisée : contenu de `apps/basic_mission/decoder/decoder.js`. Point d'entrée `decodeUplink` pour ChirpStack v4 et TTN, `Decode` pour ChirpStack v3. Jamais exécuté dans un serveur réseau : à vérifier pendant l'essai T11 |
| Serveur sans internet | ChirpStack peut tourner en local (Docker, sur un PC ou une Raspberry Pi), sans connexion sur le site. TTN ne convient pas : sa politique limite chaque appareil à 30 s d'émission par jour |
| FPorts attendus | 7 (TELEMETRY v2), 8 (STAT v2), 14 (APRS), 17 (EWSS) ; voir [01_ICD_trames.md](01_ICD_trames.md) |

**Vérification** : avant le vol, envoyer quelques trames de la carte de vol et vérifier qu'elles arrivent décodées dans l'application, avec des valeurs plausibles et les états `ok` des capteurs.

## 3. Station SDR pendant le vol

```bash
conda activate gnuradio
cd ~/thingsat_dev/riot_modules_ce26/apps/basic_mission/decoder/tools
python3 sdr_rx_lora.py --args "uhd,type=b200" --gain 30 --out ~/vol/sdr_rx.txt --record ~/vol/iq.cf32
```

- Ajouter un amplificateur faible bruit (LNA) et un filtre 868 MHz pour gagner en portée.
- `--record` garde le signal brut pour une analyse après le vol. À 2 MS/s en nombres complexes de 8 octets, cela fait 16 Mo/s, soit **environ 58 Go par heure** (175 Go pour un vol de 3 h) : prévoir un disque assez grand, ou n'enregistrer que des phases choisies.
- Le script affiche `SDR keeps up with real time`. Une alerte `only xx % of real time` signale un PC trop lent.
- La balise APRS AX.25 (869,525 MHz) est en dehors de la bande captée pour les 8 canaux. Pour la suivre aussi, il faut un second récepteur :
  `python3 sdr_rx_lora.py --freq 869525000 --sf 11 --sync-word 0x12 --args "uhd,type=b200" --out ~/vol/aprs_rx.txt`.
- Après le vol : `node ota_kpi.js --sdr ~/vol/sdr_rx.txt <clés>` et `node decode_frame.js --log ~/vol/sdr_rx.txt <clés>`.

## 4. Procédure du jour du lancement (partie charge utile)

### La veille

- [ ] Compiler le firmware de vol ([02_Firmware_mission.md](02_Firmware_mission.md) § 5) : `make clean`, puis `PROD=1 GPS_I2C_ENABLE=1 PEPS_TELEMETRY_POLL_ENABLE=1 ENDPOINTS_INC=<fichier d'identité>`. Noter le commit git du firmware.
- [ ] Vérifier que l'EUI du WM1302 de vol figure dans le fichier d'identité (sinon : « no endpoint », et rien n'est émis).
- [ ] Vérifier le serveur réseau : appareil ABP déclaré, compteur non vérifié, décodeur à jour.
- [ ] Faire un essai complet sur banc : réception par une passerelle **et** par le SDR, KPI de [06_Plan_et_rapport_de_tests.md](06_Plan_et_rapport_de_tests.md) au vert.
- [ ] Charger la batterie (PEPS) et préparer le PC de la station sol (`git pull`, environnement `gnuradio`, espace disque).

### Avant le lâcher

- [ ] **Antenne LoRa branchée avant toute mise sous tension**. Ne jamais émettre sans antenne ni charge de 50 Ω.
- [ ] Antenne GNSS dégagée. Attendre le fix : les trames doivent porter une position non nulle.
- [ ] Lancer la station SDR (avec `--record`) et vérifier la réception des premières trames.
- [ ] Dans l'application : capteurs `ok`, phase `PRELAUNCH_NOMINAL`, altitude cohérente avec le site.
- [ ] Noter l'heure UTC du lâcher.

### Pendant le vol

- [ ] Suivre la phase (`ASCENT`, puis `DESCENT` après la passivation, puis `LANDING`), l'altitude et la position.
- [ ] Surveiller l'état des capteurs et les âges (une source qui passe à `error`).
- [ ] Noter la dernière position reçue, la plus précise (TELEMETRY v2 ou APRS), pour la récupération.

### Après le vol

- [ ] Archiver `sdr_rx.txt`, `iq.cf32`, l'export du serveur réseau et le commit du firmware.
- [ ] Calculer les KPI et rédiger le rapport ([06_Plan_et_rapport_de_tests.md](06_Plan_et_rapport_de_tests.md)).
- [ ] Rappeler dans le rapport que les clés sont publiques : toute valeur incohérente reçue pendant le vol peut venir d'une trame forgée ([05_Gestion_cles.md](05_Gestion_cles.md), § 3).
