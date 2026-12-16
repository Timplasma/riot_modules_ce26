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

| Constante | Valeur |
|---|---|
| `GROUND_STABILIZATION_MS` | 10 s |
| `SENSOR_STABILITY_MS` | 10 s |
| `PRESSURE_BASELINE_SAMPLES` | 4 |
| `GPS_BASELINE_MIN_SAMPLES` | 3 |
| `GPS_CORRECTION_TIME_MS` | 15 s |
| `TAKEOFF_ALTITUDE_DELTA_M` | 50 m |
| `TAKEOFF_VERTICAL_SPEED_M_S` | 2 m/s |
| `PASSIVATION_MIN_FLIGHT_MS` | 1 h |
| `PASSIVATION_ALTITUDE_M` | 20 km au-dessus du sol |
| `PASSIVATION_TIMEOUT_MS` | 1 h 30 |
| `NOMINAL_POLL_PERIOD_SECONDS` / `LANDING_POLL_PERIOD_SECONDS` | 10 s / 60 s |

## 5. Points à trancher

1. **Blocage au sol** : si le BME680 ou le MPU6050 manque au lancement, le contrôle des capteurs n'aboutit jamais. Le plan de vol reste alors en `THINGSAT_CONFIG` : ni décollage détecté, ni passivation. Faut-il un mode dégradé, par exemple passer au bout de N minutes et utiliser l'altitude GNSS ?
2. **Passivation non exécutée** : `passivation_required` passe à vrai, mais aucune commande n'est envoyée au PEPS, et `passivation_executed` ne passe jamais à vrai. Voir [Protocole_PEPS.md](Protocole_PEPS.md), § 4.
3. **`PASSIVATION_SEQUENCE`** n'est pas implémentée : faut-il une phase intermédiaire (commande, attente de confirmation, nouvelles tentatives) avant `DESCENT` ?
4. **Nom de la phase** : après la passivation, la phase vaut `DESCENT`, alors que le ballon peut encore monter jusqu'à l'éclatement. Est-ce voulu ?
5. **Atterrissage** : il exige le BME680 et le MPU6050. Si l'un tombe en panne pendant la descente, l'atterrissage n'est jamais détecté, et la mesure reste toutes les 10 s au lieu de 60 s. Le seuil de 900 hPa suppose aussi un site d'atterrissage sous 1000 m environ.
6. **Envoi immédiat à la passivation** : une TELEMETRY v2 envoyée tout de suite après `PASSIVATION_REQUIRED` existe dans la démo (`lgw_request_period_cb()`). Faut-il l'ajouter au firmware de vol ?

## 6. Tests

- `tests/flight_plan` : tests sur PC (`make test`) avec des échantillons simulés. Ils couvrent le vol nominal, les pannes de capteurs, les seuils de décollage, la passivation, l'atterrissage et la fusion des altitudes.
- `tests/test_telemetry_v2` : le vrai plan de vol sur la carte, avec des données simulées, jusqu'à la démo de 3 minutes (`SIM_DEMO=1`).
