# Budget de liaison — UNANO

Ce document explique et justifie les choix de la liaison radio de la charge utile :
- la réglementation, dont la limite de « 1 % du temps » ;
- le choix des SF, de la largeur de bande et du coding rate ;
- la puissance d'émission ;
- le bilan de liaison, c'est-à-dire la portée ;
- la station sol ;
- l'architecture des communications, de la carte à la station sol.

Les chiffres viennent du classeur [Budget_Liaison.xlsx](Budget_Liaison.xlsx). Il recalcule tout quand on modifie une entrée, dans les feuilles « Paramètres » et « Station_sol ». Il complète [Budget_Donnees.md](Budget_Donnees.md), qui traite du volume des données. Ce budget utilise la taille actuelle de TELEMETRY v2, 105 o, alors que le budget de données du 7/12 comptait 87 o.

**Ce qui reste à confirmer** est marqué *(hypothèse)* :
- l'antenne de la nacelle (référence, gain) ;
- la puissance réellement émise par le WM1302 ;
- la station sol définitive ;
- la validation de nos émetteurs par le CNES.

**Lancement** : depuis la base de ballons du CNES d'**Aire-sur-l'Adour** (Landes, France). Les règles européennes décrites au § 2 s'appliquent donc directement.

---

## 1. Synthèse

| Indicateur | Valeur | Limite | Statut |
|---|---|---|---|
| PIRE LoRaWAN, pire cas (16 dBm conduits, antenne 2,15 dBi) | 17,65 dBm | 16,13 dBm | ⚠️ 1,5 dB de trop avec un dipôle ; 16 dBm gardés (décision du 28/12) : justifier un gain net d'antenne ≤ 0 dBi (§ 5) |
| PIRE APRS AX.25 (27 dBm conduits) | 28,65 dBm | 29,14 dBm | ✅ |
| Temps d'émission dans 865–868 MHz | 21,6 s/h | 36 s/h (1 %) | ✅ 60 % de la limite |
| Temps d'émission dans 868,0–868,6 MHz | 12,9 s/h | 36 s/h (1 %) | ✅ 36 % |
| Temps d'émission dans 869,4–869,65 MHz (APRS AX.25) | 32,2 s/h | 360 s/h (10 %) | ✅ 9 % |
| Pire cas : tout le LoRaWAN dans une seule sous-bande | 34,5 s/h | 36 s/h | ✅ 96 %, presque aucune réserve |
| Trames trop grandes pour leur SF | 1 (APRS LoRaWAN) | 0 | ⚠️ limite acceptée (décision du 28/12, § 2.3) |
| Temps d'émission TELEMETRY v2 (SF9, 118 o) | 0,636 s | | |
| Temps d'émission STAT v2 (SF10, 55 o) | 0,657 s | | |
| Portée TELEMETRY v2 (SF9), passerelle seule / avec LNA | 155 km / 288 km | marge de 10 dB | |
| Portée STAT v2 (SF10), passerelle seule / avec LNA | 207 km / 384 km | marge de 10 dB | |
| Portée TELEMETRY v2 (SF9), SDR seul | 44 km | | ⚠️ ce n'est pas une station de vol (§ 7) |
| Portée APRS AX.25 (SF11, 27 dBm) vers une station TinyGS | 733 km | horizon : 771 km | ✅ |
| Marge SF9 avec le ballon à la verticale de la station | 12,9 dB | 10 dB | ✅ |
| Effet Doppler maximal | 145 Hz | canal de 125 kHz | ✅ négligeable |

Les portées sont calculées à 16 dBm, la puissance gardée par l'équipe (décision du 28/12). À 14 dBm, elles seraient multipliées par 0,79 : 123 / 229 km pour TELEMETRY v2 et 164 / 305 km pour STAT v2.

---

## 2. Les règles du jeu : pourquoi « 1 % du temps »

### 2.1 Une bande libre, mais partagée

La bande 863–870 MHz est réservée en Europe aux **appareils à courte portée** : télécommandes, alarmes, compteurs, capteurs LoRa… On peut y émettre **sans licence**, à condition de respecter des règles communes : la norme ETSI EN 300 220 et la recommandation ERC/REC 70-03 de la CEPT.

Personne ne coordonne ces émetteurs. Pour que chacun ait sa part de la bande, la règle limite donc deux choses :
- **la puissance rayonnée** : 25 mW dans la plupart des sous-bandes ;
- **le temps d'émission** (*duty cycle*) : la part du temps pendant laquelle un appareil émet. Elle est comptée **par appareil, par sous-bande, sur une heure**.

**1 % du temps = 36 secondes d'émission par heure**, dans une sous-bande. Concrètement, après une TELEMETRY v2 de 0,636 s, un appareil qui veut rester sous 1 % doit en moyenne se taire 63 s (0,636 × 99) dans cette sous-bande.

### 2.2 Les sous-bandes et notre usage

| Sous-bande | Fréquences | Temps d'émission max | Puissance max | Notre usage |
|---|---|---|---|---|
| g | 865–868 MHz | 1 % (36 s/h) | 25 mW ERP | 5 canaux LoRaWAN : 867,1 à 867,9 MHz |
| g1 | 868,0–868,6 MHz | 1 % (36 s/h) | 25 mW ERP | 3 canaux LoRaWAN : 868,1 / 868,3 / 868,5 MHz |
| g2 | 868,7–869,2 MHz | 0,1 % | 25 mW ERP | non utilisée |
| g3 | 869,4–869,65 MHz | **10 %** (360 s/h) | **500 mW** ERP | APRS AX.25 à 869,525 MHz |
| g4 | 869,7–870 MHz | 1 % | 25 mW ERP | non utilisée |

- Notre plan de 8 canaux LoRaWAN est **à cheval sur deux sous-bandes à 1 %**. On dispose donc de 2 × 36 s par heure pour le LoRaWAN, à condition de répartir les trames entre les canaux : c'est le rôle du saut de fréquence (Design_file, 2.1).
- L'APRS AX.25 part à 869,525 MHz, dans **la seule sous-bande à 10 % et 500 mW**. C'est ce qui permet d'y émettre une trame longue (3,2 s en SF11) et forte (27 dBm).

### 2.3 Comment la mission respecte la limite

Cycle de production : un message toutes les 60 s, 6 messages par cycle, soit un cycle toutes les 6 minutes et 10 cycles par heure.

| # | Message | SF | Trame | Temps d'émission | Par heure | Sous-bande |
|---|---|---|---|---|---|---|
| 1 | TELEMETRY v2 | 9 | 118 o | 0,636 s | 6,36 s | LoRaWAN (8 canaux) |
| 2 | APRS LoRaWAN | 10 | ≈ 111 o *(hypothèse)* | 1,108 s | 11,08 s | LoRaWAN (8 canaux) |
| 3 | APRS AX.25 | 11 (CR 4/8) | ≈ 95 o *(hypothèse)* | 3,215 s | 32,15 s | 869,525 MHz |
| 4 | TELEMETRY v2 | 9 | 118 o | 0,636 s | 6,36 s | LoRaWAN (8 canaux) |
| 5 | EWSS | 10 | 29 o | 0,412 s | 4,12 s | LoRaWAN (8 canaux) |
| 6 | STAT v2 | 10 | 55 o | 0,657 s | 6,57 s | LoRaWAN (8 canaux) |

- **LoRaWAN** : 34,5 s par heure au total, réparties à 5/8 dans g (21,6 s/h) et à 3/8 dans g1 (12,9 s/h). Les deux sous-bandes sont sous la limite.
- **Pire cas** : même si toutes les trames LoRaWAN tombaient dans une seule sous-bande, on resterait sous 36 s/h, mais avec seulement 1,5 s de réserve. **Tout ajout au cycle doit être recalculé** dans le classeur.
- **APRS LoRaWAN trop grand** : son texte d'environ 98 o dépasse les 51 o autorisés en SF10. En SF9 (115 o autorisés), il ne coûterait plus que 5,9 s/h au lieu de 11,1, et le total LoRaWAN descendrait à 29,4 s/h. **L'équipe a décidé de le laisser tel quel (28/12)** : c'est une limite acceptée.
- **Essais au sol** : l'application de test émet une trame par minute (0,67 % et 0,40 %). La démo de 3 minutes s'arrête d'elle-même, ce qui permet 6 démos par heure au plus.

### 2.4 Puissance : ERP et PIRE

- **ERP** : puissance rayonnée comparée à un dipôle demi-onde, l'unité de la réglementation européenne.
- **PIRE** : puissance rayonnée comparée à une antenne isotrope, l'unité du bilan de liaison. **PIRE = ERP + 2,15 dB.**
- PIRE = puissance conduite − pertes du câble + gain de l'antenne (en dBi).

| Limite | ERP | PIRE |
|---|---|---|
| 25 mW (g, g1) | 14 dBm | 16,15 dBm (c'est aussi la PIRE par défaut du LoRaWAN en EU868 : 16 dBm) |
| 500 mW (g3) | 27 dBm | 29,15 dBm |

### 2.5 Autres règles

- **Taille maximale des trames en LoRaWAN EU868** : 222 o en SF7 et SF8, **115 o en SF9**, **51 o en SF10 à SF12**. Cette règle du LoRaWAN, plus que la physique, fixe les couples taille / SF (§ 4).
- **Lancement en France** (base du CNES d'Aire-sur-l'Adour) : les règles ETSI / CEPT ci-dessus s'appliquent directement ; en France, elles sont reprises par l'ARCEP. Les émetteurs de la charge utile (fréquences, puissances, temps d'émission) sont à déclarer au CNES, qui valide l'émission en vol et sa compatibilité avec ses propres liaisons.
- **The Things Network** : sa politique d'usage équitable limite chaque appareil à 30 s d'émission **par jour**. Nous en émettons environ 35 **par heure** : le vol doit passer par notre propre serveur réseau (ChirpStack, docs/04_Segment_sol.md).

---

## 3. LoRa en bref : SF, largeur de bande, coding rate

LoRa code chaque symbole par une rampe de fréquence (*chirp*) qui balaie le canal. Le **SF** (*spreading factor*) fixe la longueur de cette rampe : un symbole dure 2^SF / BW et porte SF bits.

| SF | Durée d'un symbole | Débit utile (CR 4/5) | SNR minimal | Sensibilité, passerelle seule | TELEMETRY v2 (118 o) | STAT v2 (55 o) | Portée, passerelle seule |
|---|---|---|---|---|---|---|---|
| 7 | 1,0 ms | 5469 bit/s | −7,5 dB | −123,0 dBm | 0,200 s | 0,108 s | 87 km |
| 8 | 2,0 ms | 3125 bit/s | −10 dB | −125,5 dBm | 0,349 s | 0,195 s | 116 km |
| **9** | 4,1 ms | 1758 bit/s | −12,5 dB | −128,0 dBm | **0,636 s** | 0,349 s | **155 km** |
| **10** | 8,2 ms | 977 bit/s | −15 dB | −130,5 dBm | interdite (> 51 o) | **0,657 s** | **207 km** |
| 11 | 16,4 ms | 537 bit/s | −17,5 dB | −133,0 dBm | interdite | 1,397 s | 276 km |
| 12 | 32,8 ms | 293 bit/s | −20 dB | −135,5 dBm | interdite | 2,466 s | 368 km |

**Règle à retenir : chaque SF de plus double le temps d'émission, divise le débit par deux et fait gagner 2,5 dB de sensibilité, soit environ ×1,33 en portée.**

- **SNR négatif** : LoRa démodule **sous le niveau du bruit**, jusqu'à −20 dB en SF12. Plus le symbole est long, plus le récepteur accumule d'énergie pour le reconnaître.
- **Les SF sont quasi orthogonaux** : deux trames de SF différents sur le même canal se séparent. La passerelle SX1302 décode tous les SF en parallèle sur ses 8 canaux, et le SDR fait tourner un décodeur SF9 et un décodeur SF10 par canal.
- **Largeur de bande de 125 kHz** : c'est celle des canaux montants du LoRaWAN EU868 et des 8 démodulateurs multi-SF d'une passerelle. Toute passerelle LoRaWAN peut donc recevoir nos trames. Une bande deux fois plus étroite gagnerait 3 dB, mais doublerait le temps d'émission et n'existe pas en LoRaWAN.
- **Coding rate 4/5** : c'est celui du LoRaWAN, avec 1 bit de correction pour 4 bits utiles. Un CR de 4/8 allonge la partie utile de la trame de 60 % (8 bits émis pour 4 au lieu de 5), pour un gain faible au seuil de sensibilité. Il est gardé pour l'APRS AX.25, car c'est la configuration de TinyGS.
- **LDRO** (optimisation bas débit) : obligatoire en SF11 et SF12 à 125 kHz, car les symboles y durent plus de 16 ms. SF9 et SF10 n'en ont pas besoin.

Le temps d'émission suit la formule de Semtech (AN1200.13). Avec un en-tête explicite, un CRC, un préambule de 8 symboles et Ts = 2^SF / BW :

```
T = (8 + 4,25) × Ts + [ 8 + max( ⌈(8·PL − 4·SF + 44) / (4·(SF − 2·LDRO))⌉ × (CR + 4), 0 ) ] × Ts
```

PL est la taille de la trame complète (FRMPayload + 13 o). CR vaut 1 pour 4/5 et 4 pour 4/8.

---

## 4. Pourquoi SF9 pour TELEMETRY v2 et SF10 pour STAT v2

**TELEMETRY v2 en SF9 : le SF le plus robuste où la trame a le droit de passer.**
1. **Taille** : 105 o de contenu. Le LoRaWAN EU868 autorise 115 o en SF9, mais seulement 51 o à partir de SF10. SF9 est donc le SF le plus élevé possible.
2. **Portée** : SF9 gagne 5 dB sur SF7, soit une portée multipliée par 1,78 (155 km au lieu de 87 km avec la passerelle seule).
3. **Temps d'émission** : 0,636 s, compatible avec le budget de 36 s/h (§ 2.3).
4. **Alternatives écartées** :
   - SF8 diviserait le temps d'émission par près de deux (0,349 s), mais perdrait 2,5 dB : 116 km au lieu de 155.
   - SF10 obligerait à couper la trame en deux (2 × 51 o), avec deux en-têtes LoRaWAN et deux trames à recevoir pour avoir un état complet.

**STAT v2 en SF10 : la trame de localisation doit porter plus loin que la télémétrie.**
1. **Rôle** : STAT v2 porte la position GNSS. C'est la trame qui sert à suivre le ballon et à le retrouver. Elle doit être reçue là où TELEMETRY v2 ne l'est plus.
2. **Gain** : SF10 apporte 2,5 dB de plus que SF9, soit une portée ×1,33 (207 km au lieu de 155 km).
3. **Même coût** : avec 42 o de contenu, STAT v2 tient dans les 51 o du SF10 et dure 0,657 s, autant qu'une TELEMETRY v2 en SF9. Le gain de portée ne coûte donc rien en temps d'émission.
4. **Alternatives écartées** :
   - SF11 ou SF12 : +2,5 ou +5 dB, mais 1,4 s ou 2,5 s d'émission, et le LDRO devient obligatoire. C'est envisageable en fin de vol, pendant la récupération, quand seule la position compte.
   - SF9 : on perdrait le surcroît de portée sur la position.

**Les autres trames** : APRS LoRaWAN et EWSS suivent `MISSION_SF` = 10, et l'APRS AX.25 suit la configuration TinyGS (SF11, CR 4/8).

---

## 5. Puissance d'émission

| Émission | Réglage | PIRE, pire cas | Limite | Statut |
|---|---|---|---|---|
| LoRaWAN | `MISSION_RF_POWER` = 16 dBm (PROD), 12 dBm (dev) | 16 − 0,5 + 2,15 = **17,65 dBm** | 16,15 dBm | ⚠️ 1,5 dB de trop |
| APRS AX.25 | `TINYGS_RF_POWER` = 27 dBm | 27 − 0,5 + 2,15 = **28,65 dBm** | 29,15 dBm | ✅ |

- **LoRaWAN** : 16 dBm conduits correspondent à la PIRE maximale du LoRaWAN seulement si l'antenne n'a **aucun gain** net (gain − pertes de câble ≤ 0 dB). Avec un dipôle (2,15 dBi), la puissance conduite doit être de **14 dBm**, la valeur habituelle des objets LoRaWAN. La perte est de 2 dB de marge, soit des portées multipliées par 0,79 (§ 1). Une autre solution est de justifier le gain réel de l'antenne et les pertes de câble. **Décision de l'équipe (28/12) : 16 dBm sont gardés.** Il faut donc justifier, avec la fiche de l'antenne de la nacelle, un gain net d'au plus 0 dBi environ.
- **APRS AX.25** : 27 dBm sont conformes dans la sous-bande g3, avec 0,5 dB de marge.
- **Puissance réelle** : le WM1302 règle sa puissance par une table de gains de 12 à 27 dBm, avec des valeurs nominales et non calibrées. **À mesurer** au wattmètre ou à l'analyseur de spectre, derrière un atténuateur, avant le vol.

---

## 6. Bilan de liaison : jusqu'où la station sol entend-elle le ballon ?

### 6.1 L'équation

```
Puissance reçue = Puissance émise − pertes câble nacelle + gain antenne nacelle
                  − affaiblissement en espace libre − polarisation − atmosphère − dépointage
                  + gain antenne sol

Sensibilité     = −174 dBm/Hz + 10·log10(125 000) + facteur de bruit de la station + SNR minimal du SF

Marge           = Puissance reçue − Sensibilité        (on vise au moins 10 dB)
```

L'affaiblissement en espace libre vaut **32,44 + 20·log10(d en km) + 20·log10(f en MHz)**, soit 122 dB à 35 km et 131,7 dB à 106 km. **Chaque doublement de la distance coûte 6 dB.** La station sol reçoit donc en champ libre, car le ballon est en vue directe : c'est ce qui donne ces portées de plusieurs centaines de kilomètres avec 40 mW.

### 6.2 Hypothèses

| Terme | Valeur | Justification |
|---|---|---|
| Puissance émise | 16 dBm | `MISSION_RF_POWER` (PROD) |
| Pertes de câble, nacelle | 0,5 dB *(hypothèse)* | câble court |
| Gain de l'antenne de la nacelle | 0 dBi *(hypothèse)* | la nacelle se balance et tourne : on ne compte pas sur le maximum du lobe |
| Pertes de polarisation | 3 dB *(hypothèse)* | antennes linéaires mal alignées en moyenne |
| Pertes atmosphériques | 0,5 dB | négligeables à 868 MHz |
| Gain de l'antenne sol | 5 dBi *(hypothèse)* | colinéaire omnidirectionnelle 868 MHz |
| Facteur de bruit de la station | 7,5 dB (passerelle seule) | § 7 |
| Marge visée | 10 dB | évanouissements, balancement, incertitudes |

### 6.3 Résultats par situation de vol (passerelle SX1302 seule)

| Situation | Distance oblique | Élévation | Puissance reçue | Marge SF9 (TELEMETRY v2) | Marge SF10 (STAT v2) |
|---|---|---|---|---|---|
| A. Montée, près du site (1 km d'altitude) | 2 km | 27° | −81 dBm | 47 dB ✅ | 49 dB ✅ |
| B. À la verticale de la station (35 km), antennes hors lobe (−10 dB) | 35 km | 90° | −115 dBm | 12,9 dB ✅ | 15,4 dB ✅ |
| C. 35 km d'altitude, 100 km au sol | 106 km | 19° | −115 dBm | 13,3 dB ✅ | 15,8 dB ✅ |
| D. 35 km d'altitude, 200 km au sol | 203 km | 9° | −120 dBm | 7,7 dB ⚠️ | 10,2 dB ✅ |
| E. 35 km d'altitude, 400 km au sol | 402 km | 3,6° | −126 dBm | 1,7 dB ⚠️ | 4,2 dB ⚠️ |
| F. Près de l'horizon (750 km, −3 dB d'obstacles) | 752 km | 0,1° | −135 dBm | −6,7 dB ❌ | −4,2 dB ❌ |
| G. Descente, 5 km d'altitude, 100 km au sol (−6 dB d'obstacles) | 100 km | 2,5° | −120 dBm | 7,8 dB ⚠️ | 10,3 dB ✅ |

✅ marge d'au moins 10 dB · ⚠️ trame reçue dans de bonnes conditions, mais sans réserve · ❌ trame hors de portée

**Ce qu'il faut en retenir** :
- **La verticale n'est pas un cas facile.** La distance y est la plus courte, mais l'antenne de la nacelle (un dipôle vertical) a un creux vers le bas, et une antenne sol colinéaire en a un vers le haut. On compte 10 dB de pertes pour ces deux creux, et il reste quand même 12,9 dB de marge.
- **La distance limite la portée vers 150–200 km**, selon le SF, avec la passerelle seule. Au-delà, il faut un LNA (§ 7).
- **Autour d'Aire-sur-l'Adour** : la région est plate et rurale, ce qui donne un bruit ambiant faible et peu d'obstacles. Les Pyrénées sont à environ 90–120 km au sud, avec des sommets vers 3000 m : elles masquent les liaisons de moins de 1,5° d'élévation environ dans cette direction. Cela ne gêne pas en altitude, mais peut couper les dernières trames d'une descente au-delà des montagnes.
- **La fin de vol est le point délicat.** En descendant, l'horizon se rapproche : 291 km à 5 km d'altitude, 92 km à 500 m. L'élévation devient faible, et le relief ou la végétation s'interposent. **Les dernières positions avant l'atterrissage seront captées par la station la plus proche.** D'où l'intérêt de STAT v2 en SF10, d'une station sur un point haut et d'un récepteur mobile avec l'équipe de récupération.

### 6.4 Portée maximale pour une marge de 10 dB (distance oblique, km)

| Station sol | SF7 | SF8 | **SF9** | **SF10** | SF11 | SF12 |
|---|---|---|---|---|---|---|
| 1. Passerelle SX1302 seule | 87 | 116 | **155** | **207** | 276 | 368 |
| 2. Passerelle + LNA au mât | 162 | 216 | **288** | **384** | 512 | 683 |
| 3. SDR USRP-2900 seul | 25 | 33 | **44** | **58** | 78 | 104 |
| 4. SDR + LNA au mât | 124 | 166 | **221** | **295** | 393 | 524 |
| 5. Station TinyGS, APRS AX.25 à 27 dBm | 232 | 309 | 412 | 550 | **733** | 771 (horizon) |

### 6.5 Horizon radio et effet Doppler

- **Horizon radio** : à 35 km d'altitude, le ballon est vu jusqu'à **771 km**. Ce calcul utilise la Terre « équivalente » de rayon 4/3 × 6371 km, qui tient compte de la courbure des ondes dans l'atmosphère. Au-delà, il n'y a plus de liaison, quel que soit le SF.
- **Doppler** : le ballon se déplace d'au plus 50 m/s environ, ce qui décale la fréquence de 145 Hz, soit 0,1 % de la largeur du canal. C'est négligeable. Pour comparaison, un satellite en orbite basse comme ThingSAT subit environ ±20 kHz.

---

## 7. Station sol : pourquoi une passerelle avec un LNA

La sensibilité d'une station dépend de son **facteur de bruit** (NF) : le bruit qu'elle ajoute au bruit thermique. D'après la **formule de Friis**, c'est le premier élément de la chaîne qui compte le plus. Un câble de 2 dB placé avant le récepteur ajoute 2 dB au NF ; un LNA placé au pied de l'antenne masque le bruit de tout ce qui le suit.

| Station | NF du système | Sensibilité SF9 | Sensibilité SF10 | Portée SF9 |
|---|---|---|---|---|
| 1. Passerelle SX1302 seule (câble de 10 m avant le récepteur) | 7,5 dB | −128,0 dBm | −130,5 dBm | 155 km |
| 2. Passerelle + filtre et LNA au mât (NF 1 dB, gain 20 dB) | 2,1 dB | −133,4 dBm | −135,9 dBm | 288 km |
| 3. SDR USRP-2900 seul (NF effectif 15 dB à gain réduit *(hypothèse)*) | 17,5 dB | −117,0 dBm | −119,5 dBm | 44 km |
| 4. SDR + filtre et LNA au mât | 3,4 dB | −131,1 dBm | −133,6 dBm | 221 km |

**Recommandation pour le vol** :
- **Passerelle SX1302** (une deuxième WM1302 sur une Raspberry Pi) : elle démodule en matériel, sur les 8 canaux et tous les SF en même temps, et transmet les trames au serveur réseau.
- **LNA et filtre 868 MHz au mât**, pour 5,4 dB de sensibilité en plus, soit une portée ×1,85. Le filtre protège le LNA des émetteurs puissants proches, notamment la téléphonie mobile autour de 900 MHz.
- **Antenne colinéaire omnidirectionnelle** sur un point haut et dégagé, loin de la ville. En ville, le bruit ambiant peut ajouter 5 à 10 dB (ITU-R P.372) et annuler le bénéfice du LNA.
- **En option, une Yagi orientée** vers le ballon (environ 10 dBi), pour la fin de vol à faible élévation.
- **Le SDR** reste l'outil des essais : il enregistre le signal brut (IQ) et mesure les KPI. Sans LNA, il n'est pas une station de vol (44 km).
- **Le réseau TinyGS** (stations de radioamateurs) capte l'APRS AX.25 jusqu'à l'horizon, en secours, avec le mot de synchronisation de TinyGS (0x12), appliqué depuis le 28/12 et encore à vérifier en émission (§ 9).

Les facteurs de bruit sont des hypothèses : **l'essai de marge de liaison au câble** (tests/test_telemetry_v2/README.md, § 6) les remplacera par des mesures.

---

## 8. Architecture des communications

```
 Nacelle                                                                 Sol
 ┌──────────────────────────────────────────────┐
 │ STM32L432KC (RIOT)                            │      LoRaWAN EU868, 8 canaux,     ┌──────────────────────────┐
 │  ├─ SPI3 5 MHz ──► WM1302 (SX1302 + SX1250) ──┼──►   SF9 / SF10, 14–16 dBm ─────► │ Passerelle SX1302 + LNA  │──► serveur réseau
 │  │                  antenne 868 MHz           │                                   │ (ou SDR pour les essais) │    (ChirpStack)
 │  ├─ I2C1 100 kHz ──► BME680, MPU6050,          │      APRS AX.25, 869,525 MHz,     └──────────────────────────┘    + decoder.js
 │  │                   MCP9808, GNSS XA1110      │──►   SF11, 27 dBm ──────────────►  Réseau TinyGS (radioamateurs)
 │  ├─ UART 1 115 200 ──► PEPS (énergie)          │
 │  └─ UART 0 115 200 ──► Raspberry Pi Zero (SD)  │
 └──────────────────────────────────────────────┘
```

### 8.1 Interfaces à bord

| Lien | Bus | Pourquoi ce choix |
|---|---|---|
| WM1302 | SPI3, 5 MHz | C'est la seule interface de la version SPI du WM1302. Elle est rapide pour les registres et les tampons de trames. La version USB demanderait un hôte USB, que le STM32L432 n'a pas |
| BME680, MPU6050, MCP9808, GNSS | I2C1, 100 kHz | Bus partagé à deux fils, adresses distinctes, débits faibles (une mesure toutes les 10 s). Le GNSS en I2C libère l'UART 1 pour le PEPS |
| PEPS | UART 1, 115 200 bauds | Liaison point à point simple, disponible des deux côtés (Design_file, 1.1) |
| Raspberry Pi Zero | UART 0, 115 200 bauds | Journal complet vers la carte SD. En vol, il n'y a pas de console : l'UART 0 est libre |

### 8.2 Rôle de chaque trame radio

| Trame | Lien | Rôle |
|---|---|---|
| TELEMETRY v2 (FPort 7, SF9) | données | état complet : GNSS, plan de vol, tous les capteurs avec leur validité et leur âge |
| STAT v2 (FPort 8, SF10) | robuste | position GNSS et statistiques de la passerelle, reçues plus loin que la télémétrie |
| APRS AX.25 (869,525 MHz, SF11) | balise | position en clair pour le réseau TinyGS, jusqu'à l'horizon |
| APRS LoRaWAN (FPort 14), EWSS (FPort 17) | héritées de ThingSAT | voir Budget_Donnees.md |

### 8.3 Pourquoi le LoRaWAN plutôt que du LoRa brut

- **Réception par n'importe quelle passerelle LoRaWAN** : le format, les canaux et les SF sont standard. Une passerelle écoute 8 canaux et tous les SF en même temps.
- **Sécurité** : chaque trame est authentifiée (MIC, clé NwkSKey) et chiffrée (AES-128, clé AppSKey). Voir Design_file, 4.1.
- **Outils** : serveur réseau, décodeur (`decoder.js`), tableaux de bord.
- **Coût** : 13 o d'en-tête par trame, soit 11 % d'une TELEMETRY v2, et une taille maximale imposée par SF (§ 2.5).

### 8.4 Pourquoi un concentrateur SX1302 à bord

- **Héritage de ThingSAT** : le logiciel de vol vient d'une passerelle embarquée qui reçoit aussi les objets au sol et peut les relayer. STAT v2 compte ces trames reçues et relayées.
- **Puissance** : la table de gains va jusqu'à 27 dBm, pour la balise APRS AX.25.
- **Contreparties** : une consommation plus élevée qu'un simple émetteur LoRa, et pas d'horodatage fin sans le signal PPS du GNSS (`ENABLE_GPS=0`).

---

## 9. Points à valider

1. **Antenne de la nacelle** : référence, gain, diagramme, position (verticale, sous la nacelle) et câble. C'est l'hypothèse la plus influente du budget.
2. **Puissance LoRaWAN** : 16 dBm gardés (décision du 28/12). Justifier un gain net de l'antenne d'au plus 0 dB environ.
3. **Puissance réelle** du WM1302 à 14, 16 et 27 dBm : à mesurer.
4. **APRS LoRaWAN** : 98 o en SF10, au-dessus des 51 o autorisés. Laissé tel quel (décision du 28/12) : limite acceptée.
5. **Mot de synchronisation de l'APRS AX.25** : 0x12 appliqué depuis le 28/12 (`lgw_pkt_tx_s.sync_word`). Reste à vérifier en émission (essai T14 : SDR réglé sur 0x12, ou station TinyGS).
6. **Station sol** : construire la passerelle avec LNA et filtre, et mesurer sa sensibilité (essai de marge au câble).
7. **Déclaration au CNES** (lancement à Aire-sur-l'Adour) : liste des émetteurs (868 MHz LoRaWAN, 869,525 MHz APRS AX.25), puissances et temps d'émission, et validation de l'émission en vol.
8. **Serveur réseau** : utiliser notre propre ChirpStack, car la politique de TTN est de 30 s par jour.
9. **Réserve de temps d'émission** : 34,5 s/h sur 36 dans le pire cas. Recalculer avant tout ajout au cycle.
