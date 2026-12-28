# Spécification du plan de vol : MODÈLE À VALIDER

*Responsable : Tim. Pré-rempli le 2026-12-16 à partir du code (`apps/basic_mission/flight_plan.c` et `.h`). Le code fait foi ; ce document doit être relu et validé, et les points du § 5 tranchés.*

## 1. Entrées et rythme

- Un échantillon toutes les **10 s**, puis toutes les **60 s** après l'atterrissage. Fourni par le fil de mesure de `main.c` :
  - BME680 : pression et température, avec leur validité ;
  - MPU6050 : accélération, avec sa validité ;
  - GNSS : fix et altitude, avec leur validité.
- **Altitude barométrique** : relative au sol, calculée par `44330 × (1 − (p / p₀)^0,1903)`. La pression de référence p₀ est la moyenne de **4 échantillons** au sol.
- **Altitude fusionnée** : l'altitude barométrique, recalée sur le GNSS (au moins 3 échantillons GNSS, constante de recalage de 15 s). C'est elle qu'utilisent les règles de transition quand elle est disponible ; sinon, c'est l'altitude barométrique.

## 2. Phases et transitions

| Phase | Condition de sortie | Phase suivante | Événement |
|---|---|---|---|
| `GROUND_INIT` | 10 s écoulées | `THINGSAT_CONFIG` | `SENSOR_CHECK_STARTED` |
| `THINGSAT_CONFIG` | contrôle des capteurs réussi sans interruption pendant 10 s : BME680 **et** MPU6050 valides, altitude barométrique entre -10 et 2000 m, pression entre 300 et 1100 hPa, température entre -20 et 50 °C | `PEPS_CONFIG` | `SENSORS_READY` |
| `PEPS_CONFIG` | immédiate : la configuration du PEPS est sautée, faute de protocole | `PRELAUNCH_NOMINAL` | `PEPS_SKIPPED` |
| `PRELAUNCH_NOMINAL` | altitude ≥ sol + **50 m** et vitesse verticale > **2 m/s** | `ASCENT` | `TAKEOFF` (le chronomètre de vol démarre) |
| `ASCENT` | (**1 h** de vol **et** altitude ≥ sol + **20 km**) **ou** **1 h 30** de vol | `DESCENT` (passivation demandée) | `PASSIVATION_REQUIRED` |
| `DESCENT` | BME680 et MPU6050 valides, pression > **900 hPa**, et accélération totale entre **8,5 et 11,5 m/s²** | `LANDING` (échantillon toutes les 60 s) | `LANDED` |
| `PASSIVATION_SEQUENCE` | non implémentée (`TODO`) | — | — |
| `LANDING` | phase finale | — | — |

## 3. Sorties

Phase, dernier événement, temps de vol depuis le décollage, altitudes barométrique et fusionnée, pression, température, et les drapeaux : mesures valides, fix GNSS, passivation demandée, passivation exécutée, PEPS sauté, altitude fusionnée valide. Tout cela est transmis dans TELEMETRY v2 : voir [../01_ICD_trames.md](../01_ICD_trames.md), § 3.1 et 3.3.

## 4. Valeurs de réglage (`flight_plan.c`)

Les constantes nommées sont en tête de [flight_plan.c](../../apps/basic_mission/flight_plan.c) (lignes 8 à 19). Les autres seuils sont écrits directement dans le code : ils sont marqués « en dur » ci-dessous. Une mesure arrive toutes les 10 s : une durée de 10 s correspond donc à un échantillon.

### 4.1 Démarrage au sol

| Réglage | Valeur | Explication |
|---|---|---|
| `GROUND_STABILIZATION_MS` | 10 s | Attente après la mise sous tension avant de lancer le contrôle des capteurs, le temps qu'ils fournissent leurs premières mesures. Cela représente un seul échantillon. |
| `SENSOR_STABILITY_MS` | 10 s | Durée pendant laquelle le contrôle des capteurs doit réussir sans interruption. Au rythme de 10 s, il faut donc **2 échantillons bons consécutifs** ; un seul échec remet le compteur à zéro. Une valeur plus grande rend le contrôle plus sévère, mais retarde l'entrée en `PRELAUNCH_NOMINAL`. |
| Bornes du contrôle des capteurs (en dur) | altitude baro −10 à 2000 m, pression 300 à 1100 hPa, température −20 à 50 °C | Plages plausibles pour une nacelle posée au sol : elles écartent un capteur qui renvoie des valeurs aberrantes. L'altitude est mesurée par rapport au sol (p₀), donc proche de 0 ; 2000 m laisse de la marge. Une température hors plage, par exemple une nacelle laissée en plein soleil, bloque le contrôle. |

### 4.2 Calcul de l'altitude

| Réglage | Valeur | Explication |
|---|---|---|
| `PRESSURE_BASELINE_SAMPLES` | 4 | Nombre de mesures de pression moyennées pour fixer p₀, la pression au sol (soit 40 s). La moyenne de 4 mesures divise le bruit par 2. p₀ est fixée une seule fois, au démarrage : si la nacelle attend longtemps sur le pas de tir, chaque hPa de variation météo décale le sol d'environ 8 m. |
| Formule barométrique (en dur) | `44330 × (1 − (p/p₀)^0,1903)` | Formule de l'atmosphère standard, valable dans la troposphère, où la température baisse régulièrement avec l'altitude. Au-dessus de 11 km, la température ne baisse plus et la formule sous-estime l'altitude : environ 18,9 km affichés pour 20 km réels. Le recalage sur le GNSS corrige cet écart. |
| Validité de la pression (en dur) | 10 à 1200 hPa | Hors de cette plage, la mesure est ignorée. 10 hPa correspond à environ 31 km : au-delà, l'altitude barométrique n'est plus calculée. |
| Validité de l'altitude GNSS (en dur) | −1000 à 100 000 m | Simple garde-fou contre les valeurs absurdes. |
| `GPS_BASELINE_MIN_SAMPLES` | 3 | Pendant la mesure de p₀, nombre minimal d'altitudes GNSS valides (sur les 4 échantillons) pour calculer tout de suite, par une moyenne, l'écart entre GNSS et baromètre. Sinon, l'écart est pris sur la première altitude GNSS valide reçue plus tard. La moyenne atténue le bruit vertical du GNSS, souvent d'une dizaine de mètres. |
| `GPS_CORRECTION_TIME_MS` | 15 s | Constante de temps du recalage de l'altitude barométrique sur le GNSS. À chaque altitude GNSS reçue, l'écart est corrigé d'une fraction Δt / (15 s + Δt), soit 40 % avec une mesure toutes les 10 s : après 3 mesures (30 s), il reste environ 20 % de l'écart initial. Plus petite, l'altitude suit le GNSS plus vite, mais aussi son bruit. Plus grande, l'altitude est plus lisse, mais la dérive du baromètre est corrigée plus lentement. |

### 4.3 Décollage

| Réglage | Valeur | Explication |
|---|---|---|
| `TAKEOFF_ALTITUDE_DELTA_M` | 50 m | Montée minimale au-dessus du sol pour déclarer le décollage. Le sol est l'altitude mémorisée à l'entrée en `PRELAUNCH_NOMINAL`. 50 m est bien au-dessus du bruit du baromètre (environ ±1 m) et de la dérive météo sur quelques heures (environ 8 m par hPa). À une vitesse de montée typique de 5 m/s, le seuil est franchi environ 10 s après le lâcher. |
| `TAKEOFF_VERTICAL_SPEED_M_S` | 2 m/s | Vitesse verticale minimale, calculée entre deux mesures successives (10 s). Elle exige une vraie montée, qu'une dérive lente de la pression ne produit pas. Un ballon monte habituellement à 4–6 m/s, d'où une marge confortable. Au-dessus de la vitesse de montée réelle, le décollage ne serait jamais détecté. |

### 4.4 Passivation

| Réglage | Valeur | Explication |
|---|---|---|
| `PASSIVATION_MIN_FLIGHT_MS` | 1 h | Durée de vol minimale avant d'autoriser la passivation sur critère d'altitude. Elle empêche qu'une altitude fausse (erreur du baromètre, saut du GNSS) déclenche la passivation en début de vol. À 5 m/s, le ballon atteint 20 km en un peu plus d'une heure (67 min). |
| `PASSIVATION_ALTITUDE_M` | 20 km au-dessus du sol | Altitude à partir de laquelle la passivation est demandée, une fois la durée minimale écoulée. Elle laisse de la marge avant l'éclatement (36 km dans la simulation de test). Ce critère exige des mesures valides du BME680 **et** du MPU6050 : si l'un des deux est en panne, seule la limite de 1 h 30 déclenche la passivation. La raison du choix de 20 km (exigence de mission) est à confirmer par Tim. |
| `PASSIVATION_TIMEOUT_MS` | 1 h 30 | Filet de sécurité : la passivation est demandée après 1 h 30 de vol, quelles que soient l'altitude et la validité des capteurs. À 5 m/s, cela correspond à environ 27 km. Elle garantit la passivation même si un capteur est en panne ou si la montée est lente. |

### 4.5 Atterrissage (seuils en dur)

| Réglage | Valeur | Explication |
|---|---|---|
| Pression | > 900 hPa | 900 hPa correspond à environ 1000 m d'altitude. Le seuil suppose donc un terrain d'atterrissage plus bas. Il est franchi avant le contact au sol : pour un terrain à 200 m d'altitude et une descente à 5 m/s, `LANDED` peut être déclaré 2 à 3 minutes avant le posé. |
| Accélération totale | 8,5 à 11,5 m/s² | Le module de l'accélération doit rester proche de g (9,81 m/s²) : la nacelle ne subit ni choc ni fort balancement. Le code compare le carré du module à 72,25 et 132,25. Une seule mesure suffit, sans durée minimale. En descente stable sous parachute, l'accéléromètre mesure lui aussi environ 1 g : ce critère écarte surtout les secousses, et c'est le seuil de pression qui fait l'essentiel de la détection. |

### 4.6 Rythme des mesures

| Réglage | Valeur | Explication |
|---|---|---|
| `NOMINAL_POLL_PERIOD_SECONDS` | 10 s | Période des mesures et des mises à jour du plan de vol jusqu'à l'atterrissage. Elle fixe la résolution de toutes les durées ci-dessus et le pas de calcul de la vitesse verticale. Elle est indépendante du rythme d'émission radio (`PERIODIC_CALLBACK_IN_SEC`). |
| `LANDING_POLL_PERIOD_SECONDS` | 60 s | Période après l'atterrissage : 6 fois moins de mesures, donc moins de consommation pendant l'attente de la récupération. |

## 5. Points à trancher

1. **Blocage au sol** : si le BME680 ou le MPU6050 manque au lancement, le contrôle des capteurs n'aboutit jamais. Le plan de vol reste alors en `THINGSAT_CONFIG` : ni décollage détecté, ni passivation. Faut-il un mode dégradé, par exemple passer au bout de N minutes et utiliser l'altitude GNSS ?
2. **Passivation non exécutée** : `passivation_required` passe à vrai, mais aucune commande n'est envoyée au PEPS, et `passivation_executed` ne passe jamais à vrai. Les commandes sont validées depuis les tests de Théo ; il reste à les appeler depuis le plan de vol. Voir [../07_Reste_a_faire_Tim_Theo.md](../07_Reste_a_faire_Tim_Theo.md), § 3, et [Protocole_PEPS.md](Protocole_PEPS.md), § 4.
3. **`PASSIVATION_SEQUENCE`** n'est pas implémentée : faut-il une phase intermédiaire (commande, attente de confirmation, nouvelles tentatives) avant `DESCENT` ?
4. **Nom de la phase** : après la passivation, la phase vaut `DESCENT`, alors que le ballon peut encore monter jusqu'à l'éclatement. Est-ce voulu ?
5. **Atterrissage** : il exige le BME680 et le MPU6050. Si l'un tombe en panne pendant la descente, l'atterrissage n'est jamais détecté, et la mesure reste toutes les 10 s au lieu de 60 s. Le seuil de 900 hPa suppose aussi un site d'atterrissage sous 1000 m environ.
6. **Envoi immédiat à la passivation** : une TELEMETRY v2 envoyée tout de suite après `PASSIVATION_REQUIRED` existe dans la démo (`lgw_request_period_cb()`). Faut-il l'ajouter au firmware de vol ?
7. **Mesure de l'altitude au-dessus de 9 km** : le BME680 n'est spécifié qu'entre 300 et 1100 hPa, soit jusqu'à environ 9 km, et la formule barométrique sous-estime l'altitude d'environ 1 km à 20 km (§ 4.2). Le seuil de passivation à 20 km repose donc sur le recalage GNSS. À vérifier en essai (chambre à vide) ou sur les données d'un vol précédent.

## 6. Tests

- `tests/flight_plan` : tests sur PC (`make test`) avec des échantillons simulés. Ils couvrent le vol nominal, les pannes de capteurs, les seuils de décollage, la passivation, l'atterrissage et la fusion des altitudes.
- `tests/test_telemetry_v2` : le vrai plan de vol sur la carte, avec des données simulées, jusqu'à la démo de 3 minutes (`SIM_DEMO=1`).
