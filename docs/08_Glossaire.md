# Glossaire

*Les termes et sigles utilisés dans la documentation de la charge utile UNANO, par ordre alphabétique. Pour chacun : ce que c'est, puis son rôle dans le projet.*

## Radio et LoRaWAN

| Terme | Signification | Dans le projet |
|---|---|---|
| **ABP** (*Activation By Personalization*) | Mode d'activation LoRaWAN où l'adresse et les clés sont fixées dans le firmware, sans échange avec le réseau au démarrage | Mode utilisé : le ballon n'attend aucune trame du sol |
| **AppSKey** (*Application Session Key*) | Clé AES-128 qui chiffre le contenu des trames | Clé publique ([05_Gestion_cles.md](05_Gestion_cles.md)) : les données ne sont pas confidentielles |
| **APRS** (*Automatic Packet Reporting System*) | Format radioamateur de messages de position en texte | Envoyé deux fois par cycle : en LoRaWAN (FPort 14) et en AX.25 pour TinyGS |
| **AX.25** | Format de trame radioamateur | Balise APRS de production, à 869,525 MHz en SF11, hors LoRaWAN et non chiffrée |
| **Bande passante (BW)** | Largeur du canal radio | 125 kHz pour toutes les trames de vol |
| **CR** (*Coding Rate*, taux de codage) | Part de bits de correction d'erreurs dans une trame LoRa : 4/5 signifie 5 bits émis pour 4 bits utiles | 4/5 pour le LoRaWAN, 4/8 pour la balise AX.25 |
| **CRC** (*Cyclic Redundancy Check*) | Somme de contrôle qui détecte une trame abîmée pendant la transmission | Une trame dont le CRC est faux est rejetée à la réception |
| **DevAddr** | Adresse de 4 octets d'un appareil LoRaWAN, en clair dans chaque trame | Associée à l'EUI du WM1302 dans le fichier d'identité |
| **Duty cycle** (temps d'émission) | Part du temps pendant laquelle un appareil émet | Limité à 1 % par sous-bande et par heure en Europe, soit 36 s par heure ([../Budget_Liaison.md](../Budget_Liaison.md), § 2) |
| **ERP** / **PIRE** | Puissance rayonnée, mesurée par rapport à un dipôle (ERP) ou à une antenne isotrope (PIRE, en anglais EIRP). PIRE = ERP + 2,15 dB | Limite de 25 mW ERP, soit 16,13 dBm de PIRE, sur nos canaux LoRaWAN |
| **EU868** | Plan de fréquences LoRaWAN européen (863–870 MHz) | Plan utilisé, avec 8 canaux de 867,1 à 868,5 MHz |
| **EUI** (*Extended Unique Identifier*) | Identifiant unique de 8 octets d'un équipement | L'EUI du WM1302 doit figurer dans le fichier d'identité, sinon la carte n'émet rien |
| **FCnt** (*Frame Counter*) | Compteur de trames montantes, incrémenté à chaque trame | Repart de 0 à chaque redémarrage (ABP) : le serveur réseau doit ignorer ce compteur |
| **FPort** | Numéro qui indique le type de contenu d'une trame LoRaWAN | 7 : TELEMETRY v2, 8 : STAT v2, 14 : APRS, 17 : EWSS |
| **FRMPayload** | Contenu utile d'une trame LoRaWAN, chiffré | 105 o pour TELEMETRY v2, 42 o pour STAT v2 |
| **LDRO** (*Low Data Rate Optimization*) | Option LoRa obligatoire quand les symboles durent plus de 16 ms (SF11 et SF12 à 125 kHz) | Active pour la balise AX.25 en SF11 seulement |
| **LoRa** | Modulation radio à étalement de spectre, très robuste au bruit | Modulation de toutes les trames |
| **LoRaWAN** | Protocole réseau au-dessus de LoRa : adresses, clés, compteurs, passerelles, serveur réseau | Protocole des trames TELEMETRY v2 et STAT v2 |
| **MIC** (*Message Integrity Code*) | Signature de 4 octets calculée avec la NwkSKey | Prouve qu'une trame n'a pas été abîmée. Les clés étant publiques, il ne prouve pas à lui seul qu'elle vient de notre carte |
| **NwkSKey** (*Network Session Key*) | Clé AES-128 qui signe les trames (MIC) | Clé publique |
| **Passerelle** (*gateway*) | Récepteur LoRaWAN qui écoute plusieurs canaux et tous les SF en même temps, et transmet les trames au serveur réseau | Recommandée pour la station sol de vol (SX1302) |
| **PHYPayload** | Trame LoRaWAN complète : en-tête + FRMPayload + MIC, soit FRMPayload + 13 o | 118 o pour TELEMETRY v2, 55 o pour STAT v2 |
| **RX2** | Fenêtre de réception descendante du LoRaWAN, à 869,525 MHz en EU868 | Les passerelles n'y écoutent pas les trames montantes |
| **Serveur réseau** (*network server*) | Logiciel qui vérifie, déchiffre et décode les trames reçues par les passerelles (ChirpStack, TTN) | ChirpStack en local recommandé ; jamais essayé à ce jour |
| **SF** (*Spreading Factor*, facteur d'étalement) | Longueur d'un symbole LoRa. Chaque SF de plus double le temps d'émission et gagne 2,5 dB de sensibilité | SF9 pour TELEMETRY v2, SF10 pour STAT v2 |
| **Sous-bande** (g, g1, g3…) | Portion de la bande 863–870 MHz avec ses propres limites de puissance et de temps d'émission | g (865–868 MHz) et g1 (868,0–868,6 MHz) pour le LoRaWAN, g3 (869,4–869,65 MHz) pour la balise |
| **Sync word** (mot de synchronisation) | Valeur qui distingue des réseaux LoRa sur une même fréquence | 0x34 pour le LoRaWAN public, 0x12 pour TinyGS |
| **TinyGS** | Réseau mondial de stations de réception LoRa tenu par des radioamateurs | Reçoit la balise APRS AX.25 |
| **ToA** (*Time on Air*) | Durée d'émission d'une trame | 0,636 s pour TELEMETRY v2, 0,657 s pour STAT v2 |
| **TTN** (*The Things Network*) | Réseau LoRaWAN communautaire | Ne convient pas : il limite chaque appareil à 30 s d'émission par jour |

## Bilan de liaison et station sol

| Terme | Signification | Dans le projet |
|---|---|---|
| **Affaiblissement en espace libre** | Perte du signal due à la seule distance : 32,44 + 20·log10(d en km) + 20·log10(f en MHz) | 122 dB à 35 km |
| **dBm**, **dBi** | dBm : puissance par rapport à 1 mW. dBi : gain d'antenne par rapport à une antenne isotrope | — |
| **Horizon radio** | Distance maximale de visibilité entre le ballon et le sol | 771 km à 35 km d'altitude |
| **IQ** | Signal radio brut numérisé (composantes I et Q) | Enregistré par le SDR avec `--record`, pour l'analyser après coup |
| **LNA** (*Low Noise Amplifier*) | Amplificateur faible bruit, placé au pied de l'antenne de réception | Environ 5 dB de sensibilité en plus, soit une portée multipliée par 1,85 |
| **Marge de liaison** | Écart entre la puissance reçue et la sensibilité du récepteur | 10 dB visés |
| **NF** (*Noise Figure*, facteur de bruit) | Bruit ajouté par un récepteur | Détermine la sensibilité de la station sol |
| **SDR** (*Software Defined Radio*) | Récepteur radio dont le traitement est fait par logiciel | NI USRP-2900 avec GNU Radio et gr-lora_sdr, pour les essais |
| **Sensibilité** | Puissance minimale qu'un récepteur sait décoder | Environ −128 dBm en SF9 avec une passerelle seule |

## Essais

| Terme | Signification | Dans le projet |
|---|---|---|
| **KPI** (*Key Performance Indicator*) | Indicateur chiffré de réussite d'un essai | Calculés par `ota_kpi.js` ([06_Plan_et_rapport_de_tests.md](06_Plan_et_rapport_de_tests.md)) |
| **OTA** (*Over The Air*) | Essai par une vraie transmission radio | Essais T3 à T5 avec le SDR |
| **PER** (*Packet Error Rate*) | Part des trames émises qui ne sont pas reçues intactes | Objectif sur banc : 1 % au plus |
| **SIM_DEMO** | Option de l'application de test qui rejoue tout le plan de vol en 3 minutes | Démo, voir le README de `tests/test_telemetry_v2` |

## Charge utile, matériel et logiciel

| Terme | Signification | Dans le projet |
|---|---|---|
| **Âge** (d'une mesure) | Secondes écoulées depuis la dernière bonne mesure d'une source ; 255 = jamais reçue | Un âge par source dans le bloc capteurs de TELEMETRY v2 |
| **BME680** | Capteur de pression, de température et d'humidité (I2C 0x76) | Altitude barométrique du plan de vol |
| **Bloc capteurs** | Partie de 58 o de TELEMETRY v2 qui porte les mesures du PEPS, du BME680, du MPU6050 et du MCP9808 | Rempli par `data_hub.c` |
| **ChirpStack** | Serveur réseau LoRaWAN libre, qui peut tourner sans internet | Recommandé pour le vol |
| **conda** | Gestionnaire d'environnements logiciels | L'environnement `gnuradio` porte la station SDR |
| **GNSS** | Système de positionnement par satellites (GPS, Galileo…) | Module XA1110, lu en I2C |
| **I2C**, **SPI**, **UART** | Bus de communication entre composants | I2C : capteurs et GNSS ; SPI : WM1302 ; UART 0 : Raspberry Pi ; UART 1 : PEPS |
| **ICD** (*Interface Control Document*) | Description de référence d'une interface, octet par octet | [01_ICD_trames.md](01_ICD_trames.md) |
| **MCP9808** | Capteur de température de la carte (I2C 0x18) | Dans le bloc capteurs |
| **MPU6050** | Accéléromètre et gyroscope (I2C 0x68), sans magnétomètre | Détection du décollage et de l'atterrissage |
| **Nucleo** (`nucleo-l432kc-protoseed`) | Carte de développement STM32L432KC utilisée comme carte ThingSAT | Carte de la charge utile |
| **Passivation** | Mise en sécurité de l'énergie de la nacelle en fin de mission : séquence `ARM`, `CONFIRM`, `EXECUTE` sur les cibles SOLAR, PAYLOAD et DISCHARGE du PEPS | Décidée par le plan de vol ; pas encore exécutée en vol ([07_Reste_a_faire_Tim_Theo.md](07_Reste_a_faire_Tim_Theo.md)) |
| **PEPS** | Sous-système d'énergie de la nacelle : batterie, panneaux solaires, relais de passivation, et leur télémétrie | Relié à la carte ThingSAT par l'UART 1 |
| **Plan de vol** | Automate qui suit les phases du vol (sol, montée, passivation, descente, atterrissage) à partir des mesures | `flight_plan.c` ([modeles/Specification_plan_de_vol.md](modeles/Specification_plan_de_vol.md)) |
| **PROD** | Option de compilation : `PROD=1` pour le vol, `PROD=0` pour le développement | Change les clés, la période, la puissance, les SF et la balise ([02_Firmware_mission.md](02_Firmware_mission.md)) |
| **Raspberry Pi Zero** | Petit ordinateur qui doit enregistrer les mesures sur carte SD | Sur l'UART 0 ; protocole encore à définir |
| **RIOT** | Système d'exploitation temps réel pour microcontrôleurs | Base du firmware |
| **SX1302**, **WM1302** | SX1302 : concentrateur LoRa de Semtech. WM1302 : module qui l'embarque, avec deux radios SX1250 | Émetteur de la charge utile, en SPI |
| **ThingSAT** | Projet d'origine du firmware (passerelle LoRa embarquée sur satellite et ballons) | Code hérité dans `apps/basic_mission` |
| **Valeur « non disponible »** | Valeur réservée qui signale l'absence de mesure : `0x8000`, `0xFFFF`, `0x80000000`, `0xFFFFFFFF` ou `0xFF` selon le type | Une source en panne n'empêche pas l'envoi de la trame |
| **Watchdog** (chien de garde) | Minuterie qui redémarre la carte si le logiciel se bloque | Désactivé par défaut (`ENABLE_WDT_ZTIMER=0`) |
