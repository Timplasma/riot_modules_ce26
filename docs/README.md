# Documentation de la charge utile UNANO (ThingSAT)

*Créé le 2026-12-16. Ces documents portent sur la charge utile : la carte ThingSAT, ses capteurs, le GNSS, ses liaisons avec le PEPS et la Raspberry Pi, les trames radio et le segment sol. Le reste du dépôt (modules RIOT hérités de Thingsat) est documenté dans les README de chaque module.*

**Pour reprendre le projet, commencer par [00_Passation.md](00_Passation.md).**

| Document | Contenu | Pour qui | État |
|---|---|---|---|
| [00_Passation.md](00_Passation.md) | passation : état du projet, accès, mise en route, pièges, firmware de vol, tâches par priorité, décisions prises | repreneur | à jour (28/12) |
| [01_ICD_trames.md](01_ICD_trames.md) | TELEMETRY v2 et STAT v2 octet par octet, FPorts, valeurs « non disponible », décodage | segment sol, équipe | à jour |
| [02_Firmware_mission.md](02_Firmware_mission.md) | organisation du firmware, options de compilation, développement et production, commandes, limitations connues | développeurs | à jour |
| [03_Cablage.md](03_Cablage.md) | broches, bus SPI, I2C et UART, adresses des composants | intégration matérielle | à compléter (alimentation, connecteurs, cavaliers) |
| [04_Segment_sol.md](04_Segment_sol.md) | serveur réseau, station SDR, procédure du jour du lancement | opérations | à jour (partie charge utile) |
| [05_Gestion_cles.md](05_Gestion_cles.md) | clés LoRaWAN : risques, constat, décision du 28/12 (clés inchangées et publiques) | équipe | à jour |
| [06_Plan_et_rapport_de_tests.md](06_Plan_et_rapport_de_tests.md) | indicateurs, plan de tests, résultats datés | équipe, encadrants | à tenir à jour après chaque essai |
| [07_Reste_a_faire_Tim_Theo.md](07_Reste_a_faire_Tim_Theo.md) | ce que Tim (plan de vol, dépôt) et Théo (PEPS) ont fait, et ce qu'ils doivent encore ajouter, dont la passivation en vol | Tim, Théo, repreneur | à jour (28/12) |
| [08_Glossaire.md](08_Glossaire.md) | les termes et sigles du projet (radio, LoRaWAN, station sol, essais, matériel), avec leur rôle dans le projet | tous | à jour (28/12) |
| [modeles/Protocole_PEPS.md](modeles/Protocole_PEPS.md) | protocole UART 1, pré-rempli à partir du code | Théo | **à valider** |
| [modeles/Protocole_RaspberryPi.md](modeles/Protocole_RaspberryPi.md) | protocole UART 0 vers la carte SD | à désigner | **à rédiger** |
| [modeles/Specification_plan_de_vol.md](modeles/Specification_plan_de_vol.md) | phases, seuils et transitions, pré-remplis à partir du code | Tim | **à valider** |

Autres documents utiles :
- [../Design_file.md](../Design_file.md) : les choix de conception et leurs justifications chiffrées.
- [../Budget_Liaison.md](../Budget_Liaison.md) et [../Budget_Donnees.md](../Budget_Donnees.md) : budgets de liaison radio et de données, avec leurs classeurs Excel.
- [../tests/test_telemetry_v2/README.md](../tests/test_telemetry_v2/README.md) : récupération du code, compilation, essais radio avec le SDR, démo de 3 minutes.
- `apps/basic_mission/README.md` : README d'origine du firmware Thingsat (configurations des précédentes missions).

## Points critiques pour le vol

*Mise à jour : 2026-12-28.*

1. **La passivation n'est pas exécutée en vol.** Les commandes de passivation fonctionnent depuis les tests de Théo, mais la mission ne les envoie pas encore quand le plan de vol décide de passiver ([07_Reste_a_faire_Tim_Theo.md](07_Reste_a_faire_Tim_Theo.md), § 3).
2. **Le plan de vol reste bloqué au sol** si le BME680 ou le MPU6050 manque ([modeles/Specification_plan_de_vol.md](modeles/Specification_plan_de_vol.md), § 5).
3. **La réception de vol n'a jamais été essayée** (passerelle, serveur réseau, `decoder.js`). Le serveur doit ignorer le compteur de trames, sinon les trames sont rejetées après un redémarrage en vol ([04_Segment_sol.md](04_Segment_sol.md)).
4. **Avec `PROD=1`, l'EUI de la carte doit figurer dans le fichier d'identité**, sinon rien n'est émis. La carte d'essai n'est pas dans `endpoints_prod.inc` ([00_Passation.md](00_Passation.md), § 6).
5. **Puissance de 16 dBm** : elle est conforme si le gain net de l'antenne ne dépasse pas 0 dBi environ. À justifier avec la fiche de l'antenne (`Budget_Liaison.md`, § 5).

## Règles de mise à jour

- Un changement de format de trame met à jour, le même jour, le firmware, `decoder.js` et [01_ICD_trames.md](01_ICD_trames.md).
- Chaque essai ajoute une ligne au rapport de tests, avec sa date, ses résultats chiffrés et le commit du firmware.
- Aucune clé ni aucun mot de passe dans ces documents : le dépôt est public.
