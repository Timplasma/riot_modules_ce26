# Travaux de Tim et Théo : ce qui est fait, ce qui reste à ajouter

*État au 2026-12-28, d'après le code des branches `main` et `add_data_handling`. Chaque tâche indique où intervenir et comment vérifier qu'elle est terminée. Cocher la case et noter le commit une fois la tâche faite.*

**Le point le plus important pour le vol : la passivation.** Les commandes de passivation fonctionnent quand on les envoie depuis un test, mais la mission ne les envoie pas encore quand le plan de vol décide de passiver. C'est la tâche commune de Tim et de Théo (§ 3).

---

## 1. Théo : liaison avec le PEPS (UART 1)

### Ce qui est fait

| Élément | Où | État |
|---|---|---|
| Protocole texte sur l'UART 1 à 115 200 bauds : `TELEMETRY`, `STATUS`, `ARM` / `CONFIRM` / `EXECUTE <cible>`, `RESET <cible>`, avec les cibles `SOLAR`, `PAYLOAD` et `DISCHARGE` | `apps/basic_mission/peps_link.c` | dans le firmware de mission |
| Lecture de la télémétrie du PEPS dans la mission, envoyée dans le bloc capteurs de TELEMETRY v2 | `peps_link.c`, `data_hub.c` | actif avec `PEPS_TELEMETRY_POLL_ENABLE=1` |
| Test de la liaison série (`PING_THINGSAT`) | `tests/test_uart_peps` | validé sur la carte |
| Console interactive : `status`, `tm`, `passivate`, `reset`, `arm`, `confirm`, `execute`, `raw` | `tests/test_peps_shell` | validé sur la carte |
| **Passivation de chaque cible depuis ThingSAT** : `ARM`, `CONFIRM`, `EXECUTE`, attente de `OK` à chaque étape, puis contrôle par `STATUS` (`STATE <cible> PASSIVATED`) et remise à zéro (`RESET`, `STATE <cible> NORMAL`) | `tests/test_peps_discharge`, `test_peps_payload`, `test_peps_solar` | validé sur la carte (commits du 16/12 sur `main`) |

### Ce qui reste à ajouter

- [ ] **Rendre la passivation de la mission aussi stricte que les tests.** Aujourd'hui, `peps_passivate_target()` compte une étape comme réussie quand le PEPS **ne répond pas** : seule une réponse `ERR` la fait échouer. Il faut reprendre la logique des tests :
  - exiger `OK` à chaque étape ;
  - vérifier `STATE <cible> PASSIVATED` par `STATUS` ;
  - réessayer un nombre fixe de fois ;
  - renvoyer le résultat de chaque cible.

  *Où* : `apps/basic_mission/peps_link.c`. *Vérification* : avec le PEPS débranché, `peps_passivate_all()` doit renvoyer un échec.
- [ ] **Partage de l'UART 1** : la lecture de la télémétrie et la passivation utilisent la même liaison. Les appeler depuis le même fil d'exécution, ou les protéger par un verrou (à décider avec Tim, § 3).
- [ ] **Lecture de la température** : `C=23.5` est lu comme 23,05 °C, et `C=-0.5` comme +0,05 °C. Deux corrections possibles : envoyer toujours 2 décimales côté PEPS, ou corriger la lecture dans `peps_link.c`.
- [ ] **Champs manquants** : la tension du shunt, les puissances et les états (charge utile, solaire, décharge) du format convenu de 30 octets n'existent pas dans les lignes `TM`. Il faut soit les ajouter au protocole, soit accepter qu'ils partent « non disponible ».
- [ ] **Remplir le modèle de protocole** [modeles/Protocole_PEPS.md](modeles/Protocole_PEPS.md) :
  - liaison physique, délais de réponse ;
  - messages que le PEPS envoie de lui-même ;
  - signification de chaque bit d'`ERROR_MASK` ;
  - captures réelles prises avec `test_peps_shell`.
- [ ] **`tests/test_uart_rpi`** met la Raspberry Pi sur l'**UART 1**. L'architecture retenue la place sur l'**UART 0**, l'UART 1 étant réservée au PEPS (Design file, 1.1) : corriger le test.
- [ ] **Supprimer `console.txt`**, commité par erreur sur `main`.

---

## 2. Tim : plan de vol, firmware de mission et dépôt

### Ce qui est fait

| Élément | Où | État |
|---|---|---|
| Plan de vol : phases, seuils, détection du décollage, décision de passivation (`PASSIVATION_REQUIRED`), détection de l'atterrissage | `apps/basic_mission/flight_plan.c` | dans le firmware |
| État du plan de vol transmis au sol : phase, événement, drapeaux `passivation_required` et `passivation_executed` | TELEMETRY v2 ([01_ICD_trames.md](01_ICD_trames.md)) | décodé par `decoder.js` |
| Tests du plan de vol sur PC (vol nominal, pannes, seuils, passivation, atterrissage) | `tests/flight_plan` (`make test`) | existants |
| Le vrai plan de vol rejoué en 3 minutes sur la carte | `tests/test_telemetry_v2` (`SIM_DEMO=1`) | validé le 16/12 |

### Ce qui reste à ajouter

- [ ] **Exécuter la passivation en vol** (§ 3, avec Théo).
- [ ] **Mode dégradé au sol** : si le BME680 ou le MPU6050 manque au lancement, le plan de vol reste bloqué en `THINGSAT_CONFIG`, sans décollage ni passivation. Il faut définir une sortie, par exemple continuer sur l'altitude GNSS au bout de N minutes. *Où* : `flight_plan.c`, cas `FLIGHT_PHASE_THINGSAT_CONFIG`. *Vérification* : un nouveau scénario dans `tests/flight_plan`.
- [ ] **Atterrissage** : il exige le BME680 et le MPU6050, et une pression supérieure à 900 hPa. Un capteur en panne, ou un atterrissage au-dessus de 1000 m d'altitude environ (les Pyrénées sont au sud d'Aire-sur-l'Adour), empêcherait de le détecter.
- [ ] **Trame immédiate à la passivation** dans la mission, comme dans la démo : il suffit d'appeler `lgw_request_period_cb()` sur `FLIGHT_EVENT_PASSIVATION_REQUIRED`, puis d'émettre une TELEMETRY v2. *Où* : `main.c` et `mission.c`. Le mécanisme existe déjà dans `lgw_cmd.c`.
- [ ] **Valider** [modeles/Specification_plan_de_vol.md](modeles/Specification_plan_de_vol.md) :
  - les valeurs de réglage et leurs explications ;
  - la raison du seuil de 20 km ;
  - le nom de la phase `DESCENT` après la passivation, alors que le ballon peut encore monter.
- [ ] **Chien de garde** : il est désactivé par défaut (`ENABLE_WDT_ZTIMER=0`). Décider s'il est activé en vol. Après un redémarrage, le compteur FCnt repart de 0 : la station sol doit l'accepter ([04_Segment_sol.md](04_Segment_sol.md)).
- [ ] **Dépôt** :
  - relire et fusionner la pull request `add_data_handling` → `main`. Elle se fusionne sans conflit depuis le 28/12 ;
  - donner au repreneur les droits d'écriture sur `Timplasma/riot_modules_ce26` ;
  - fermer les branches mortes : `feat/gps_i2c`, dont le contenu est déjà dans `add_data_handling`, et les anciennes branches `wip/*`.

---

## 3. Tim et Théo ensemble : la passivation en vol

**Aujourd'hui** :
1. Le plan de vol passe de `ASCENT` à `DESCENT` avec l'événement `PASSIVATION_REQUIRED` et met `passivation_required` à vrai.
2. **Rien n'envoie alors de commande au PEPS** : `peps_passivate_all()` n'est appelée nulle part dans la mission.
3. `passivation_executed` reste donc toujours à faux. La phase `PASSIVATION_SEQUENCE` existe, mais elle est vide (`TODO`).

**À ajouter** :
- [ ] Sur `PASSIVATION_REQUIRED`, passer en `PASSIVATION_SEQUENCE` et appeler la passivation stricte de Théo (§ 1), **depuis le fil de mesure** et non depuis la boucle radio. La boucle radio ne doit jamais attendre le PEPS.
- [ ] Si la passivation réussit, mettre `passivation_executed` à vrai, puis passer en `DESCENT`.
- [ ] Si elle échoue, réessayer, en fixant le nombre d'essais et le délai entre eux. Fixer aussi le comportement si l'échec persiste : passer quand même en `DESCENT`, en laissant `passivation_executed` à faux pour que le sol le voie.
- [ ] Compiler le firmware de vol avec `PEPS_TELEMETRY_POLL_ENABLE=1`. C'est ce réglage qui initialise la liaison avec le PEPS ; sans lui, la passivation ne peut pas partir. Il impose aussi `GPS_I2C_ENABLE=1`.

**Vérification** :
- un scénario dans `tests/flight_plan` ;
- puis l'essai **T12** sur la carte avec le vrai PEPS ([06_Plan_et_rapport_de_tests.md](06_Plan_et_rapport_de_tests.md)) : la passivation part au bon moment, le PEPS confirme `PASSIVATED` pour les 3 cibles, et TELEMETRY v2 montre `passivation_executed` à vrai ;
- pour aller vite, la démo de 3 minutes (`SIM_DEMO=1`) déclenche `PASSIVATION_REQUIRED` à 1:30 et peut servir de banc.

---

## 4. Déjà réglé côté charge utile (pour mémoire)

Ces points ne demandent rien à Tim ni à Théo :
- TELEMETRY v2 et STAT v2 sont émises, et la sélection des messages dans `mission.c` a été corrigée ;
- un capteur en panne n'arrête plus les mesures : ses champs partent « non disponible » ;
- le PEPS est sur l'UART 1, et le GNSS est lu en I2C ;
- le mot de synchronisation TinyGS (0x12) est appliqué à la balise APRS AX.25 (28/12) ;
- le nouvel appel à `mpu6050_init()` de `main` est repris dans la branche (28/12).

**Décisions de l'équipe** (28/12) :
- les clés LoRaWAN restent telles quelles, et elles sont **publiques** ;
- les réglages radio ne changent pas (puissance, SF, cycle des trames) ;
- l'APRS LoRaWAN reste tel quel.

Voir [00_Passation.md](00_Passation.md).
