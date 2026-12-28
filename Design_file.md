# Design file : charge utile ThingSAT / UNANO

Dossier de conception de la charge utile du ballon : choix techniques, dimensionnements et justifications. Il sert de rendu à la fin du projet.

**Périmètre** : la carte ThingSAT (STM32L432KC + passerelle LoRa WM1302 / SX1302), ses capteurs (BME680, MPU6050, MCP9808), le GNSS XA1110 en I2C, le lien avec le PEPS (UART 1) et la Raspberry Pi Zero (UART 0, carte SD), les trames TELEMETRY v2 et STAT v2, et la station de réception au sol.

**Mise à jour** : une entrée est ajoutée à chaque question tranchée pendant le projet. Chaque entrée donne la question, la réponse retenue, sa justification (chiffres, contraintes) et les alternatives écartées.

---

## 1. Architecture du système

### 1.1. Sur quelles UART brancher le PEPS et la Raspberry Pi ?
*Date : 2026-12-16*

**Réponse** :
- Le PEPS est sur l'**UART 1** (USART1, broches D4/D5 selon les cavaliers JP3/JP4).
- La Raspberry Pi Zero est sur l'**UART 0** (USART2, la même que le port USB du ST-Link).
- Le GNSS XA1110 est lu en **I2C**.

**Justification** :
- L'UART 1 est aussi celle du GNSS quand il fonctionne en mode UART. Quand le PEPS est interrogé, le GNSS doit donc être lu en I2C. La compilation s'arrête si ce n'est pas le cas.
- En vol, il n'y a pas de console (`STDIO_TARGET=null`) : l'UART 0 est laissée au lien avec la Raspberry Pi. En test, la console est sur l'UART 0 (`STDIO_TARGET=uart0`), donc sur l'USB.
- Avantage : pendant les tests, la console USB reste disponible même quand on lit le vrai PEPS.

**Alternatives écartées** : le PEPS sur l'UART 0, l'affectation initiale. Il partageait alors l'UART de la console : en test, on ne pouvait pas lire le PEPS et garder la console en même temps.

### 1.2. Comment la charge utile communique-t-elle, de la carte à la station sol ?
*Date : 2026-12-17 · détails : [Budget_Liaison.md](Budget_Liaison.md), § 8*

**Réponse** :
- **À bord**, le STM32L432KC pilote :
  - le WM1302 (SX1302 + SX1250) en **SPI3 à 5 MHz** ;
  - les capteurs et le GNSS en **I2C1 à 100 kHz** ;
  - le PEPS sur l'**UART 1** ;
  - la Raspberry Pi Zero (carte SD) sur l'**UART 0**.
- **Par radio**, deux liaisons :
  - le **LoRaWAN EU868** sur 8 canaux : TELEMETRY v2 en SF9 pour les données, STAT v2 en SF10 pour la position, plus robuste ;
  - une **balise APRS AX.25** à 869,525 MHz en SF11, pour le réseau de radioamateurs TinyGS.
- **Au sol** :
  - une passerelle SX1302 (avec LNA pour le vol), un serveur réseau à nous (ChirpStack) et le décodeur `decoder.js` ;
  - le SDR et GNU Radio pour les essais.

**Justification** :
- **SPI pour le WM1302** : c'est la seule interface de sa version SPI. La version USB demanderait un hôte USB, que le STM32L432 n'a pas.
- **I2C pour les capteurs** : un bus à deux fils partagé, des adresses distinctes, des débits faibles. Mettre le GNSS en I2C libère l'UART 1 pour le PEPS.
- **LoRaWAN plutôt que LoRa brut** :
  - n'importe quelle passerelle LoRaWAN reçoit nos trames, sur 8 canaux et tous les SF à la fois ;
  - chaque trame est authentifiée et chiffrée en AES-128 (4.1) ;
  - on dispose d'outils standard : serveur réseau, décodeur, tableaux de bord.
  - Le coût est de 13 o d'en-tête par trame, soit 11 % d'une TELEMETRY v2.
- **Un concentrateur SX1302 à bord** : c'est l'héritage du logiciel de vol de ThingSAT, une passerelle embarquée qui reçoit aussi les objets au sol et peut les relayer. Sa table de gains monte jusqu'à 27 dBm, ce qui sert à la balise APRS AX.25.

**Alternatives écartées** :
- **Un simple module LoRa** (SX1262) : il consomme moins, mais on perdrait la réception multi-canaux et l'héritage du code ThingSAT.
- **Du LoRa brut pour toutes les trames** : il faudrait une station propriétaire, sans chiffrement standard. Les passerelles LoRaWAN ne pourraient plus recevoir nos trames.

## 2. Liaison radio et dimensionnement

### 2.1. Pourquoi la charge utile change-t-elle de canal à chaque trame ?
*Date : 2026-12-16*

**Réponse** : la carte émet chaque trame sur le canal suivant du plan de fréquences de la passerelle : 868,1, 868,3, 868,5, 867,1, 867,3, 867,5, 867,7 puis 867,9 MHz, et recommence.

**Justification** :
- **Réglementation EU868 (ETSI EN 300 220)** : le temps d'émission est limité à 1 % par sous-bande, en g (863–868 MHz) comme en g1 (868,0–868,6 MHz). Avec une trame par minute (motif TELEMETRY v2, TELEMETRY v2, STAT v2), le temps sur l'air vaut 636 ms en SF9 (118 octets) et 657 ms en SF10 (55 octets), soit en moyenne 1,07 % du temps. Sur un seul canal, la limite serait dépassée.
- **Répartition** : 5 canaux sont en g et 3 en g1. Les trames se répartissent donc en environ 0,67 % dans g et 0,40 % dans g1, sous la limite de 1 %. Sur 28 minutes de vol simulé, `ota_kpi.js` mesure 0,65 % et 0,42 %.
- **Diversité de fréquence** : un brouillage ou un évanouissement sur un canal ne fait perdre qu'une trame sur 8.
- **LoRaWAN** : la norme demande de répartir les émissions sur les canaux. Une passerelle standard écoute les 8 canaux en même temps, donc le saut de fréquence ne lui coûte rien.

**Alternatives écartées** : un canal fixe à 869,525 MHz (sous-bande g3, limite de 10 %). C'est la fréquence de la fenêtre de réception descendante RX2 en EU868 : les passerelles LoRaWAN n'y écoutent pas les trames montantes. Ce canal n'est gardé que pour des diagnostics au SDR (`SIM_TX_FREQ_HZ=869525000`).

### 2.2. Que veut dire la limite de « 1 % du temps » ?
*Date : 2026-12-17 · détails : [Budget_Liaison.md](Budget_Liaison.md), § 2*

**Réponse** : dans la bande 863–870 MHz, on émet sans licence, mais chaque appareil ne doit pas émettre plus d'**1 % du temps par sous-bande, mesuré sur une heure**, soit **36 s par heure**. La puissance est aussi limitée, à **25 mW ERP** (16,13 dBm de PIRE). Seule la sous-bande 869,4–869,65 MHz autorise **10 % du temps et 500 mW**.

**Justification** :
- **Pourquoi cette règle** : la bande est partagée sans coordination (télécommandes, alarmes, capteurs). Limiter le temps et la puissance de chacun réduit les collisions et laisse la place aux autres (ETSI EN 300 220, ERC/REC 70-03).
- **Ce que cela impose** : après une TELEMETRY v2 de 0,636 s, il faut en moyenne 63 s de silence dans la même sous-bande.
- **Notre usage en production** (cycle de 6 messages, un toutes les 60 s) :
  - 865–868 MHz : 21,6 s/h, soit 60 % de la limite ;
  - 868,0–868,6 MHz : 12,9 s/h, soit 36 % ;
  - APRS AX.25 à 869,525 MHz : 32,2 s/h sur 360 autorisées.
- **Pire cas** : même si tout le LoRaWAN tombait dans une seule sous-bande, on serait à 34,5 s/h. C'est conforme, mais avec presque aucune réserve : tout ajout au cycle doit être recalculé (Budget_Liaison.xlsx).
- **Autres règles** :
  - le LoRaWAN EU868 limite la charge utile à 115 o en SF9 et à 51 o de SF10 à SF12 ;
  - le lancement a lieu en France, depuis la base du CNES d'Aire-sur-l'Adour : ces règles ETSI / CEPT s'appliquent directement (reprises en France par l'ARCEP). Nos émetteurs sont à déclarer au CNES, qui valide l'émission en vol ;
  - The Things Network limite chaque appareil à 30 s par jour, d'où l'usage de notre propre serveur réseau.

**Alternatives écartées** : écouter avant d'émettre (LBT + AFA), que la norme autorise à la place de la limite de temps. Elle est plus complexe et inutile à notre débit.

### 2.3. Pourquoi SF9 pour TELEMETRY v2 et SF10 pour STAT v2 ?
*Date : 2026-12-17 · détails : [Budget_Liaison.md](Budget_Liaison.md), § 3 et 4*

**Réponse** :
- **TELEMETRY v2** (105 o) en **SF9** : 0,636 s d'émission.
- **STAT v2** (42 o) en **SF10** : 0,657 s d'émission.
- Les deux trames sont émises en 125 kHz, avec un coding rate de 4/5.

**Justification** :
- **Règle de base** : chaque SF de plus double le temps d'émission, divise le débit par deux et gagne 2,5 dB de sensibilité, soit environ ×1,33 en portée.
- **TELEMETRY v2** :
  - 105 o ne passent qu'en SF7 à SF9, car le LoRaWAN autorise 115 o en SF9 et seulement 51 o au-delà ;
  - SF9 est le plus robuste de ces trois SF : il gagne 5 dB sur SF7, soit 155 km de portée au lieu de 87 km avec la passerelle seule.
- **STAT v2** :
  - c'est la trame de localisation : elle doit porter plus loin que la télémétrie ;
  - SF10 gagne 2,5 dB sur SF9 (207 km au lieu de 155 km) ;
  - avec 42 o, elle tient dans les 51 o autorisés et coûte le même temps d'émission qu'une TELEMETRY v2. Le gain de portée est donc gratuit.
- **125 kHz** : c'est la largeur des canaux montants du LoRaWAN EU868 et des démodulateurs multi-SF des passerelles. Toute passerelle peut donc nous recevoir.
- **CR 4/5** : c'est celui du LoRaWAN. Le 4/8 allongerait la charge utile de 60 % pour un gain faible.

**Alternatives écartées** :
- **TELEMETRY v2 en SF8** : moitié moins de temps d'émission, mais 2,5 dB de moins (116 km au lieu de 155).
- **TELEMETRY v2 en SF10** : la trame serait coupée en deux, avec deux en-têtes et deux trames à recevoir.
- **STAT v2 en SF11 ou SF12** : 1,4 ou 2,5 s d'émission et LDRO obligatoire. C'est envisageable seulement en phase de récupération.

### 2.4. Quelle puissance d'émission ?
*Date : 2026-12-17, décision de l'équipe le 2026-12-28 · détails : [Budget_Liaison.md](Budget_Liaison.md), § 5*

**Réponse (décision du 2026-12-28)** :
- **LoRaWAN** : **16 dBm conduits** (`MISSION_RF_POWER`, production), le réglage actuel, gardé par l'équipe. C'est conforme à condition que le **gain net de l'antenne de la nacelle** (gain moins pertes de câble) ne dépasse pas 0 dBi environ. Il faut le justifier avec la fiche technique de l'antenne.
- **APRS AX.25** : 27 dBm conduits, conformes.

**Justification** :
- **La limite** : 25 mW ERP, soit 16,13 dBm de PIRE (puissance rayonnée). La PIRE par défaut du LoRaWAN en EU868 est de 16 dBm.
- **Avec 16 dBm conduits** :
  - avec une antenne sans gain net, la PIRE vaut au plus 16 dBm, sous 16,13 dBm : c'est conforme ;
  - avec un dipôle (2,15 dBi) et 0,5 dB de câble, elle atteint 17,65 dBm, soit 1,5 dB de trop. Il faudrait alors descendre à 14 dBm, ce qui coûte 2 dB de marge : TELEMETRY v2 porterait à 123 km au lieu de 155 avec la passerelle seule.
- **APRS AX.25** : 27 − 0,5 + 2,15 = 28,65 dBm de PIRE, sous les 29,14 dBm autorisés en 869,4–869,65 MHz.
- **Puissance réelle** : la table de gains du WM1302 (12 à 27 dBm) est nominale et non calibrée. Il faut mesurer la puissance réellement émise avant le vol.

**Alternatives écartées** : passer à 14 dBm par précaution, sans connaître l'antenne. On perdrait 2 dB de marge, peut-être pour rien. L'équipe a préféré garder 16 dBm et justifier l'antenne.

### 2.5. Jusqu'où la station sol entend-elle le ballon (bilan de liaison) ?
*Date : 2026-12-17 · détails : [Budget_Liaison.md](Budget_Liaison.md), § 6 et 7 ; calculs : Budget_Liaison.xlsx*

**Réponse** : pour une marge de 10 dB, avec 16 dBm émis :
- **TELEMETRY v2 (SF9)** : 155 km avec une passerelle SX1302 seule, **288 km avec un LNA au mât** ;
- **STAT v2 (SF10)** : 207 km et **384 km** ;
- **APRS AX.25** vers une station TinyGS : 733 km, presque l'horizon radio (771 km à 35 km d'altitude).

**Justification** :
- **Équation** : puissance reçue = PIRE − affaiblissement en espace libre − polarisation (3 dB) − atmosphère (0,5 dB) − dépointage + gain de l'antenne sol (5 dBi). La marge est la puissance reçue moins la sensibilité, qui vaut −174 dBm/Hz + 10·log10(125 kHz) + NF + SNR minimal du SF.
- **Distance** : l'affaiblissement en espace libre est de 122 dB à 35 km. Chaque doublement de la distance coûte 6 dB.
- **À la verticale** : malgré 10 dB de pertes dues aux creux des antennes vers le haut et vers le bas, il reste 12,9 dB de marge en SF9.
- **Fin de vol** : l'horizon se rapproche (291 km à 5 km d'altitude, 92 km à 500 m). Les dernières positions seront captées par la station la plus proche, d'où STAT v2 en SF10, une station sur un point haut et un récepteur mobile pour la récupération.
- **Station sol** (formule de Friis) :
  - un câble de 10 m avant la passerelle porte son NF à 7,5 dB ;
  - un LNA au pied de l'antenne le ramène à 2,1 dB, soit 5,4 dB de sensibilité en plus et une portée ×1,85 ;
  - le SDR seul (NF effectif d'environ 15 dB à gain réduit, une hypothèse à mesurer) ne porte qu'à 44 km.
- **Doppler** : 145 Hz à 50 m/s, soit 0,1 % du canal. C'est négligeable.

**Alternatives écartées** :
- **Le SDR comme station de vol** : sans LNA, sa portée est trop faible, et il démodule en logiciel. Il reste l'outil des essais.
- **Des SF plus élevés pour la télémétrie** : la trame serait trop grande pour le LoRaWAN, et le temps d'émission trop long.

## 3. Formats de trames et budget de données

### 3.1. Que signifient les champs « age » de TELEMETRY v2 ?
*Date : 2026-12-16*

**Réponse** :

| Champ | Taille | Signification |
|---|---|---|
| `age_peps_s`, `age_bme_s`, `age_imu_s`, `age_mcp_s` (bloc capteurs) | 1 octet chacun | Secondes écoulées entre la dernière bonne mesure de la source et la construction de la trame, de 0 à 254 (plafonné). 255 = jamais reçue depuis le démarrage. |
| `sensors_age` (en-tête TELEMETRY v2) | 2 octets | Âge de la source valide la plus récente : indique d'un coup d'œil la fraîcheur du bloc. `null` si aucune source n'est valide. |

Les âges se lisent avec le bit de validité de chaque source :
- **bit à 1** : la valeur transmise a cet âge ;
- **bit à 0** : la source est en panne depuis cet âge, et ses champs portent la valeur « non disponible » (voir 5.1).

L'instant d'une mesure vaut l'heure de la trame (champ `localtime`) moins son âge. Les âges sont en secondes réelles de la carte, pas en temps simulé : dans la démo accélérée, ils restent à 0 ou 1 s.

**Justification** :
- Les mesures et les émissions ne sont pas synchronisées : les capteurs sont lus toutes les 10 s (période du plan de vol), le PEPS au rythme de son lien, et les trames partent toutes les 60 s. Sans âge, le sol ne pourrait ni dater une mesure, ni repérer une source figée.
- Un octet suffit par source : une source qui n'a rien donné depuis plus de 254 s est de toute façon en panne.
- Coût total : 6 octets (4 dans le bloc capteurs, 2 dans l'en-tête).

**Alternatives écartées** : un horodatage absolu par source (4 octets × 4 = 16 octets), trop cher pour le budget d'une trame SF9 (115 octets au maximum).

### 3.2. Quelle précision de position porte chaque trame ?
*Date : 2026-12-16*

| Trame | Codage de la position | Précision | Part des trames en production |
|---|---|---|---|
| TELEMETRY v2 (SF9) | nombres à virgule flottante (float32) | mieux que 1 m | 2 sur 6 |
| APRS LoRaWAN (FPort 14, SF10) | texte APRS, au centième de minute | environ 18 m | 1 sur 6 |
| APRS AX.25 (réseau TinyGS) | texte APRS | environ 18 m | 1 sur 6 |
| STAT v2 (SF10) | 24 bits compressés (`pack_coord.c`) | environ 300 m × 600 m | 1 sur 6 |

**Décision** : la faible précision de STAT v2 est une limitation connue, pas un problème. La position précise arrive par TELEMETRY v2 et par APRS. L'APRS LoRaWAN part en SF10, comme STAT v2 : il est donc aussi robuste, avec une précision de 18 m. STAT v2 sert de secours.

**Alternatives écartées** : modifier `pack_coord.c` (mise à l'échelle sur 2³¹ au lieu de 2²³, pour environ 1 m). Cela change aussi le format de STAT v1 et des trames existantes, et touche au code GNSS de l'équipe.

## 4. Sécurité LoRaWAN

### 4.1. À quoi servent la NwkSKey et l'AppSKey ?
*Date : 2026-12-16*

**Réponse** : ce sont les deux clés AES-128 d'une session LoRaWAN en mode ABP (*Activation By Personalization*).

| Clé | Rôle | Connue de |
|---|---|---|
| NwkSKey (clé de session réseau) | Elle calcule le MIC, une signature de 4 octets (AES-CMAC) en fin de trame. Le récepteur vérifie ainsi que la trame vient bien de notre DevAddr et n'a pas été modifiée. | la carte et le serveur réseau |
| AppSKey (clé de session applicative) | Elle chiffre les données de la trame (le FRMPayload : 105 octets en TELEMETRY v2, 42 en STAT v2), sans ajouter d'octet. Seul le serveur d'application lit les mesures. | la carte et le serveur d'application |

L'en-tête (DevAddr, compteur FCnt, FPort) reste en clair. Au sol, nos outils utilisent la NwkSKey pour reconnaître nos trames et écarter les trames étrangères ou abîmées, et l'AppSKey pour déchiffrer les mesures.

**Justification** : le mode ABP fixe les clés dans le firmware (`endpoints_*.inc`). Il évite la procédure de connexion au réseau (OTAA), qui demande une voie descendante fiable, ce que le ballon n'a pas.

**Points de vigilance** :
- Les clés de développement sont publiques dans le dépôt : n'importe qui peut lire et fabriquer des trames avec. Les clés de vol doivent rester secrètes, hors du dépôt public.
- En ABP, le compteur FCnt repart de 0 à chaque redémarrage de la carte (voir 7).

**Alternatives écartées** : OTAA, faute de voie descendante fiable pendant le vol.

## 5. Capteurs, GNSS et robustesse

### 5.1. Que se passe-t-il quand un capteur est défaillant ?
*Date : 2026-12-16*

**Réponse** : la défaillance d'un capteur ne touche que ses propres champs. Chaque champ du bloc capteurs a une **valeur sentinelle** réservée : une valeur impossible pour une mesure, connue de l'émetteur et du récepteur, qui veut dire « non disponible ». Chaque source a aussi un bit de validité et un âge.

| Type de champ | Sentinelle « non disponible » |
|---|---|
| entier signé 16 bits | `0x8000` (-32768) |
| entier non signé 16 bits | `0xFFFF` |
| entier signé 32 bits | `0x80000000` |
| entier non signé 32 bits | `0xFFFFFFFF` |
| octet (états, masque d'erreurs, âge) | `0xFF` |

Les mesures des capteurs de la carte ThingSAT sont bornées à la valeur voisine, pour ne jamais être confondues avec une sentinelle. Le décodeur traduit les sentinelles en `null`.

| État d'une source (PEPS, BME680, MPU6050, MCP9808) | Bit de validité | Âge (octet) | Champs |
|---|---|---|---|
| Dernière mesure bonne | 1 | âge de la mesure, en s | valeurs mesurées |
| En panne (absente, erreur I2C, pas de réponse) | 0 | secondes depuis la dernière bonne mesure | sentinelles |
| Jamais reçue depuis le démarrage | 0 | 255 | sentinelles |

**Fonctionnement à bord** :
- Chaque capteur est démarré et lu indépendamment. La boucle de mesure, qui alimente aussi le GNSS et le plan de vol, tourne toujours.
- Un capteur absent au démarrage, ou en erreur 3 fois de suite, est réinitialisé toutes les 6 mesures. Il reprend ainsi automatiquement après une panne passagère, par exemple un blocage I2C dû au froid.
- Le décodeur sol affiche `ok`, `error` ou `never_received` pour chaque source.

**Justification** :
- Une panne isolée ne doit faire perdre ni les autres mesures, ni le plan de vol.
- Une valeur ancienne ne doit jamais être transmise comme si elle était fraîche.
- La solution ne coûte aucun octet : les sentinelles sont prises dans la plage de chaque type, et le bloc capteurs garde ses 58 octets.
- Elle se vérifie de bout en bout avec `SIM_SENSOR_FAULTS=1` : l'application de test simule alors un MCP9808 absent et un MPU6050 en panne 2 minutes sur 5.

**Alternatives écartées** :
- Arrêter toutes les mesures dès qu'un capteur manque : c'était le comportement initial, qui faisait perdre aussi le GNSS du plan de vol.
- Répéter la dernière valeur connue : le sol ne peut plus distinguer une mesure fraîche d'une mesure périmée.
- Un octet de statut séparé par champ : il ajoute des octets au budget, pour la même information.

## 6. Station sol, tests et indicateurs (KPI)

### 6.1. Comment recevoir au sol une charge utile qui change de canal à chaque trame ?
*Date : 2026-12-16*

**Réponse (décision)** : la station de test de base est un SDR NI USRP-2900 (équivalent Ettus B200) avec GNU Radio et gr-lora_sdr. Elle écoute **les 8 canaux du plan en même temps** (`sdr_rx_lora.py`), ce qui permet de tester la configuration de vol réelle, avec saut de fréquence.

**Dimensionnement** :
- **Bande à couvrir** : les 8 canaux de 125 kHz occupent 867,0375 à 868,5625 MHz, soit 1,525 MHz.
- **Fréquence centrale** : 867,8 MHz, à 100 kHz des canaux voisins (demi-largeur de canal de 62,5 kHz + 37,5 kHz de garde). Le pic parasite du centre de bande d'un SDR (composante continue) tombe ainsi hors de tout canal.
- **Échantillonnage** : 2 MS/s. Le bord du canal le plus éloigné est à 762,5 kHz du centre, soit 76 % de la demi-bande, en dessous du seuil de 80 % retenu pour rester dans la partie plate du filtre anti-repliement. En USB 2, cela fait 8 Mo/s (4 octets par échantillon), ce qui passe sans difficulté.
- **Extraction des canaux** : chaque canal est ramené à 0 Hz, filtré (passe-bas à 80 kHz) et décimé par 8, jusqu'à 250 kS/s, soit 2 échantillons par chip LoRa.
- **Décodage** : un décodeur par canal et par SF (SF9 pour TELEMETRY v2, SF10 pour STAT v2), soit 16 décodeurs en parallèle. Le script garde aussi un mode « un seul canal » (`--freq`) et un mode « quelques canaux » (`--channels`), pour un PC moins puissant.

**Indicateurs adaptés au saut de fréquence** (`ota_kpi.js`) :
- PER par type de trame et **par canal**. Sans la console de la carte, le canal d'une trame perdue se déduit de son FCnt (canal = FCnt modulo 8).
- **Temps d'émission par sous-bande**, comparé à la limite réglementaire. Il n'est jugé que sur un test de 5 minutes ou plus.
- MIC, contenu décodé identique à celui émis, et zéro trame corrompue acceptée.

**Alternatives écartées** :
- Un SDR sur un seul canal : il ne capte qu'une trame sur 8 en configuration de vol, et oblige à modifier le firmware (fréquence fixe) pour tester.
- Une passerelle LoRaWAN 8 canaux (une deuxième WM1302 sur une Raspberry Pi) : elle est native et 10 à 15 dB plus sensible, mais n'enregistre pas le signal brut (IQ) pour l'analyse. **Elle reste l'option recommandée pour la station sol du vol.**

**Résultat (2026-12-16)** : réception validée sur les 8 canaux, avec la carte en saut de fréquence. Le script contrôle lui-même la tenue du temps réel : il affiche une alerte s'il traite moins de 95 % des échantillons. Le premier essai sans réception venait d'un firmware compilé avec une mauvaise commande ; pour éviter cela, faire `make clean` à chaque changement d'options.

### 6.2. Comment montrer tout le plan de vol en démonstration ?
*Date : 2026-12-16*

**Réponse** : une démo accélérée de 3 minutes (`SIM_DEMO=1` dans `tests/test_telemetry_v2`). Elle fait tourner le vrai code du plan de vol sur des données simulées, avec le temps accéléré ×51, une trame toutes les 15 s, une trame immédiate à la passivation, et l'arrêt des émissions à 3 min 15 s.

| Temps réel | Temps de vol simulé | Événement |
|---|---|---|
| 0:11 | 610 s | décollage détecté (+50 m et plus de 2 m/s) |
| 1:30 | 4600 s | passivation (1 h de vol **et** 20 km au-dessus du sol) |
| 1:57 | 6000 s | éclatement à 27 km |
| 2:49 | 8630 s | atterrissage détecté (pression supérieure à 900 hPa) |
| 3:15 | — | fin des émissions |

**Dimensionnement** :
- **Facteur d'accélération** : à 5 m/s de montée, la passivation se déclenche à 4600 s de vol simulé. Le facteur vaut donc 4600 / 90 ≈ 51.
- **Pas de simulation** : chaque pas représente 10 s de vol, la période d'échantillonnage du plan de vol. Le plan de vol reçoit ainsi ses mesures au même rythme qu'en vol réel. Les pas sont exécutés toutes les 196 ms sur un horaire fixe, pour que le temps de calcul ne décale pas la passivation.
- **Éclatement à 27 km** au lieu de 36 km, pour que l'atterrissage arrive avant 3 minutes.
- **Trame immédiate à la passivation** : c'est une TELEMETRY v2, la trame qui porte l'état du plan de vol. La fonction `lgw_request_period_cb()` demande à la boucle de la passerelle d'émettre tout de suite, dès que l'émetteur est libre ; la période repart de cette émission. Le coût est d'une trame en plus.
- **Temps d'émission** : 13 trames et 8,4 s d'émission par démo. La limite est de 1 % par heure et par sous-bande, soit 36 s, ce qui permet environ 6 démos par heure. Sans l'arrêt à 3 min 15 s, une trame toutes les 15 s représenterait environ 4 % du temps, au-dessus de la limite.

**Alternatives écartées** :
- Réduire les seuils du plan de vol pour la démo : on ne montrerait plus le vrai plan de vol.
- Garder l'accélération ×10 : la simulation dure 19 minutes, trop long pour une démo.
- Émettre en continu toutes les 15 s : dépasse la limite réglementaire.

## 7. Questions ouvertes

*Mise à jour : 2026-12-28*

- **Compteur de trames en ABP** : FCnt repart de 0 à chaque redémarrage de la carte. Il faut désactiver la vérification du compteur sur le serveur réseau, ou sauvegarder FCnt. Sinon, après un redémarrage du watchdog en vol, toutes les trames suivantes sont rejetées.
- **Plan de vol sans BME680 ou MPU6050** : le contrôle au sol exige ces deux capteurs. Si l'un manque au lancement, le plan de vol reste bloqué avant le décollage et la passivation n'est jamais déclenchée. Un mode dégradé est à définir, par exemple continuer sur l'altitude GNSS après un délai.
- **Identité de production** : l'EUI du WM1302 de vol doit figurer dans le fichier d'identité utilisé avec `PROD=1`, sinon rien n'est émis. La carte d'essai n'est pas dans `endpoints_prod.inc`.
- **Trame immédiate à la passivation dans le firmware de mission** : elle n'existe aujourd'hui que dans la démo (6.2). Le même mécanisme (`lgw_request_period_cb()`) peut l'apporter à la mission, en accord avec Tim (plan de vol).
- **Antenne de la nacelle** : référence, gain, diagramme, position et câble à documenter. C'est l'hypothèse la plus influente du budget de liaison (2.4, 2.5).
- **Puissance LoRaWAN** : gardée à 16 dBm (décision du 2026-12-28). Elle est conforme si le gain net de l'antenne (gain moins pertes de câble) ne dépasse pas 0 dBi environ : à justifier avec la fiche de l'antenne (2.4). Mesurer aussi la puissance réellement émise par le WM1302.
- **Balise APRS AX.25** : le mot de synchronisation de TinyGS (0x12) est appliqué depuis le 2026-12-28, mais la balise n'a jamais été émise en vrai (essai T14).
- **Passivation en vol** : les commandes de passivation sont validées depuis les tests de Théo, mais la mission ne les envoie pas encore quand le plan de vol décide de passiver (docs/07_Reste_a_faire_Tim_Theo.md, § 3).
- **Réception de vol** : la chaîne passerelle → serveur réseau → `decoder.js` n'a jamais été essayée (essai T11).
- **Station sol de vol** : passerelle SX1302 avec filtre et LNA au mât, à construire puis à mesurer (essai de marge de liaison au câble).
- **Déclaration au CNES** : lister nos émetteurs (LoRaWAN sur 867,1–868,5 MHz, APRS AX.25 à 869,525 MHz), leurs puissances et leurs temps d'émission, et faire valider l'émission en vol.
- **Atterrissage près des Pyrénées** : le plan de vol ne détecte l'atterrissage qu'au-dessus de 900 hPa, soit sous 1000 m d'altitude environ. Un atterrissage en montagne ne serait pas détecté. Les Pyrénées masquent aussi la réception des dernières trames d'une descente au-delà des montagnes.

**Questions résolues** :
- Clés LoRaWAN : inchangées et publiques (décision du 2026-12-28). Les trames ne sont pas confidentielles, et un MIC valide ne prouve plus qu'une trame vient de notre carte.
- APRS LoRaWAN : laissé tel quel (décision du 2026-12-28), environ 98 o en SF10 au-delà des 51 o du LoRaWAN EU868. Limite acceptée : un serveur réseau peut le rejeter.
- Réglages radio : inchangés (décision du 2026-12-28), voir 2.3 et 2.4.
- Pays de lancement : la France, depuis la base du CNES d'Aire-sur-l'Adour (2026-12-17). Les règles ETSI / CEPT décrites en 2.2 s'appliquent directement.
- Affectation des UART : voir 1.1.
- Sélection des trames dans la mission : le `switch` de `mission.c` portait sur l'indice de la liste et non sur le type de message. Corrigé le 2026-12-16 : STAT v2 et TELEMETRY v2 sont maintenant émis.
- Précision de la position dans STAT v2 : limitation acceptée, voir 3.2.
- Charge processeur de la station SDR : réception validée sur les 8 canaux, voir 6.1.

---

<!-- Modèle d'entrée :

### <n>. <Question posée>
*Date : AAAA-MM-JJ*

**Réponse** : ...

**Justification** : ...

**Alternatives écartées** : ...
-->
