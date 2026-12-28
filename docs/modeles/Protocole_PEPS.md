# Protocole ThingSAT ↔ PEPS (UART 1) : MODÈLE À COMPLÉTER

*Responsable : Théo. Pré-rempli le 2026-12-16 à partir de ce que fait déjà le code (`apps/basic_mission/peps_link.c`). Chaque ligne marquée « à confirmer » doit être validée ou corrigée par le PEPS.*

## 1. Liaison physique

| Paramètre | Valeur dans le code | À confirmer |
|---|---|---|
| UART ThingSAT | UART 1 (USART1) : RX PB6, TX PB7, via les cavaliers JP3/JP4 | ☐ |
| Vitesse et format | 115 200 bauds, 8 bits, sans parité, 1 bit de stop | ☐ |
| Niveaux logiques | 3,3 V ? | ☐ |
| Masse commune, connecteur, longueur du câble | — | ☐ |

## 2. Format des messages

- Texte ASCII, une commande ou une réponse par ligne, terminée par `\n`.
- ThingSAT est maître : le PEPS ne parle qu'en réponse à une commande. *À confirmer : le PEPS envoie-t-il des messages de lui-même (alarme) ?*
- Délai de réponse attendu par ThingSAT : **200 ms par ligne**.

## 3. Commandes de ThingSAT

| Commande | Réponse attendue (lignes) | Utilisation dans le code |
|---|---|---|
| `TELEMETRY` | jusqu'à 4 lignes :<br>`TM BATTERY BUS_MV=<entier> CURRENT_MA=<entier>`<br>`TM SOLAR BUS_MV=<entier> CURRENT_MA=<entier>`<br>`TM TEMPERATURE C=<degrés>.<décimales>`<br>`TM STATE ERROR_MASK=<entier>` | lecture à chaque mesure si `PEPS_TELEMETRY_POLL_ENABLE=1` |
| `ARM <cible>`, puis `CONFIRM <cible>`, puis `EXECUTE <cible>` | une ligne par étape : `OK` (les tests de Théo l'exigent), ou une ligne commençant par `ERR` | mission : passivation d'une cible, 100 ms entre les étapes (seul `ERR` fait échouer, voir § 4) |
| `RESET <cible>` | non lue | remise en service d'une cible |
| `STATUS` | `STATE <cible> NORMAL` ou `STATE <cible> PASSIVATED` (lu par les tests de Théo) | mission : envoyée après une passivation complète, réponse non lue |

`<cible>` vaut `SOLAR`, `PAYLOAD` ou `DISCHARGE`. Une passivation complète enchaîne `SOLAR`, `PAYLOAD`, puis `DISCHARGE`.

## 4. Points à trancher (importants pour le vol)

1. **La passivation n'est jamais commandée en vol** : le plan de vol décide la passivation (phase `DESCENT`), mais rien n'appelle `peps_passivate_all()`. *État au 28/12* : la séquence `ARM` → `CONFIRM` → `EXECUTE`, contrôlée par `STATUS`, est validée sur la carte par `tests/test_peps_discharge`, `test_peps_payload` et `test_peps_solar`. Il reste à l'appeler depuis le plan de vol ([../07_Reste_a_faire_Tim_Theo.md](../07_Reste_a_faire_Tim_Theo.md), § 3).
2. **Un PEPS muet compte comme une réussite** dans la mission : si le PEPS ne répond pas dans les 200 ms, l'étape est comptée comme réussie (seul `ERR` fait échouer). Les tests de Théo, eux, exigent `OK` et vérifient `STATE <cible> PASSIVATED` : `peps_link.c` doit reprendre cette logique, avec de nouvelles tentatives.
3. **Lecture de la température** : `C=23.5` est lu comme 23,05 °C (une seule décimale est prise pour des centièmes), et `C=-0.5` comme +0,05 °C (le signe est perdu entre -1 et 0). Le PEPS doit-il envoyer **toujours 2 décimales**, ou faut-il corriger la lecture ?
4. **Format de télémétrie convenu** (30 octets, `Budget_Donnees.xlsx`) : la tension du shunt, les puissances batterie et solaire et les états (charge utile, solaire, décharge) n'existent pas dans les lignes `TM`. Ils partent donc « non disponible » dans TELEMETRY v2. Faut-il ajouter ces champs au protocole ?
5. **`ERROR_MASK`** : signification de chaque bit, à documenter. La valeur 255 est réservée à « non disponible » côté trame.
6. **`STATUS`** : format de la réponse, à définir si ThingSAT doit la lire.
7. Le PEPS doit-il être configuré au démarrage (phase `PEPS_CONFIG`, aujourd'hui sautée) ? Avec quelles commandes ?

## 5. Exemples d'échanges

*À compléter avec des captures réelles (console de `tests/test_peps_shell`, commande `tm`).*
```
→ TELEMETRY
← TM BATTERY BUS_MV=3712 CURRENT_MA=74
← TM SOLAR BUS_MV=3100 CURRENT_MA=120
← TM TEMPERATURE C=23.06
← TM STATE ERROR_MASK=0
```

## 6. Test

Tests de Théo, tous avec la console sur l'USB (UART 0) et le PEPS sur l'UART 1 (USART1, 115 200 bauds) :

| Test | Rôle |
|---|---|
| `tests/test_uart_peps` | liaison série : envoie `PING_THINGSAT` et attend la réponse |
| `tests/test_peps_shell` | console interactive : `status`, `tm`, `passivate`, `reset`, `arm` / `confirm` / `execute`, `raw` |
| `tests/test_peps_discharge`, `test_peps_payload`, `test_peps_solar` | séquence de passivation automatique d'une cible (`ARM`, `CONFIRM`, `EXECUTE`, vérification de l'état, puis `RESET`) |

Voir aussi l'essai T12 dans [../06_Plan_et_rapport_de_tests.md](../06_Plan_et_rapport_de_tests.md).
