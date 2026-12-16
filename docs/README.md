# Documentation de la charge utile UNANO (ThingSAT)

*Créé le 2026-12-16. Ces documents portent sur la charge utile : la carte ThingSAT, ses capteurs, le GNSS, ses liaisons avec le PEPS et la Raspberry Pi, les trames radio et le segment sol. Le reste du dépôt (modules RIOT hérités de Thingsat) est documenté dans les README de chaque module.*

| Document | Contenu | Pour qui | État |
|---|---|---|---|
| [01_ICD_trames.md](01_ICD_trames.md) | TELEMETRY v2 et STAT v2 octet par octet, FPorts, valeurs « non disponible », décodage | segment sol, équipe | à jour |
| [02_Firmware_mission.md](02_Firmware_mission.md) | organisation du firmware, options de compilation, développement et production, commandes, limitations connues | développeurs | à jour |
| [03_Cablage.md](03_Cablage.md) | broches, bus SPI, I2C et UART, adresses des composants | intégration matérielle | à compléter (alimentation, connecteurs, cavaliers) |
| [04_Segment_sol.md](04_Segment_sol.md) | serveur réseau, station SDR, procédure du jour du lancement | opérations | à jour (partie charge utile) |
| [05_Gestion_cles.md](05_Gestion_cles.md) | clés LoRaWAN : risques, constat, procédure pour le vol | équipe, responsable des clés | décisions à prendre (§ 4) |
| [06_Plan_et_rapport_de_tests.md](06_Plan_et_rapport_de_tests.md) | indicateurs, plan de tests, résultats datés | équipe, encadrants | à tenir à jour après chaque essai |
| [modeles/Protocole_PEPS.md](modeles/Protocole_PEPS.md) | protocole UART 1, pré-rempli à partir du code | Théo | **à valider** |
| [modeles/Protocole_RaspberryPi.md](modeles/Protocole_RaspberryPi.md) | protocole UART 0 vers la carte SD | à désigner | **à rédiger** |
| [modeles/Specification_plan_de_vol.md](modeles/Specification_plan_de_vol.md) | phases, seuils et transitions, pré-remplis à partir du code | Tim | **à valider** |

Autres documents utiles :
- `tests/test_telemetry_v2/README.md` : récupération du code, compilation, essais radio avec le SDR, démo de 3 minutes.
- `apps/basic_mission/README.md` : README d'origine du firmware Thingsat (configurations des précédentes missions).

## Points critiques pour le vol, relevés en rédigeant

1. **La passivation n'est pas commandée au PEPS**, alors que le plan de vol la décide ([modeles/Protocole_PEPS.md](modeles/Protocole_PEPS.md), § 4).
2. **Le plan de vol reste bloqué au sol** si le BME680 ou le MPU6050 manque ([modeles/Specification_plan_de_vol.md](modeles/Specification_plan_de_vol.md), § 5).
3. **Des clés de production sont publiées dans le dépôt** : il faut une identité neuve, gardée hors du dépôt ([05_Gestion_cles.md](05_Gestion_cles.md)).
4. **Le serveur réseau doit ignorer le compteur de trames**, sinon les trames sont rejetées après un redémarrage en vol ([04_Segment_sol.md](04_Segment_sol.md)).
5. **Trame APRS AX.25 de production** : le mot de synchronisation de TinyGS n'est pas appliqué ([02_Firmware_mission.md](02_Firmware_mission.md), § 6).

## Règles de mise à jour

- Un changement de format de trame met à jour, le même jour, le firmware, `decoder.js` et [01_ICD_trames.md](01_ICD_trames.md).
- Chaque essai ajoute une ligne au rapport de tests, avec sa date, ses résultats chiffrés et le commit du firmware.
- Aucune clé ni aucun mot de passe dans ces documents : le dépôt est public.
