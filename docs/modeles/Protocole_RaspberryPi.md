# Protocole ThingSAT ↔ Raspberry Pi Zero (UART 0, carte SD) : MODÈLE À COMPLÉTER

*Responsable : à désigner. Créé le 2026-12-16. Rien n'est encore défini ni codé pour cette liaison.*

## 1. But

Enregistrer à bord, sur la carte SD de la Raspberry Pi Zero WH, les données qui ne passent pas toutes par la radio (mesures à pleine cadence, journaux), pour les récupérer après le vol.

## 2. Liaison physique

| Paramètre | Valeur proposée | À confirmer |
|---|---|---|
| UART ThingSAT | UART 0 (USART2) : TX PA2, RX PA3 | ☐ |
| Vitesse | 115 200 bauds, 8 bits, sans parité, 1 bit de stop (celle de la console) | ☐ |
| Sens | ThingSAT → Pi seulement, ou dans les deux sens ? | ☐ |
| Niveaux, masse, connecteur | 3,3 V des deux côtés | ☐ |

**Attention** : l'UART 0 est aussi la sortie USB du ST-Link. En vol, il n'y a pas de console (`STDIO_TARGET=null`). Si la console est activée (`uart0` ou `ra`), tous les messages de débogage partent aussi vers la Pi.

## 3. Questions à trancher

1. **Que faut-il enregistrer ?** Chaque trame émise (TELEMETRY v2 et STAT v2 en clair) ? Toutes les mesures, toutes les 10 s ? Les événements du plan de vol ? Les trames d'autres ballons reçues par la passerelle ?
2. **Format** : binaire (même structure que les trames, compact) ou texte (CSV ou lignes `clé=valeur`, lisible) ? Avec un horodatage par ligne ?
3. **Débit et volume** : estimer les octets par seconde et la taille totale pour 3 h de vol, par rapport à la capacité de la carte SD.
4. **Intégrité** : somme de contrôle par ligne ? Que faire d'une ligne abîmée ?
5. **Robustesse** : comportement si la Pi n'est pas prête (temps de démarrage de Linux) ou s'arrête en vol ; la Pi ne doit jamais bloquer ThingSAT. Comment éviter de corrompre la carte SD à la coupure de l'alimentation (système de fichiers en lecture seule, fichiers par blocs, `sync`) ?
6. **Alimentation** : consommation de la Pi, rapportée à l'autonomie de la batterie du PEPS.
7. **Démarrage de l'enregistrement** : dès la mise sous tension, ou sur commande de ThingSAT ?

## 4. Spécification retenue

*À rédiger une fois les questions tranchées : format des lignes, exemple, organisation des fichiers sur la carte SD, procédure de récupération après le vol.*
