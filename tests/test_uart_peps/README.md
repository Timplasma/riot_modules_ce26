# Test UART Ping/Pong avec PEPS

Cette application RIOT vérifie la communication série entre une carte
`nucleo-l432kc-protoseed` et le module PEPS.

Le programme envoie périodiquement la ligne :

```text
PING_THINGSAT
```

sur l'UART relié au PEPS. Il attend une réponse pendant 500 ms, affiche la
ligne reçue sur la console série, puis recommence toutes les secondes.

## Fonctionnement

- `UART_DEV(0)` est réservé à la console USB utilisée par `printf`, `puts`
  et la commande RIOT `term` ;
- `UART_DEV(1)` correspond à USART1 et est utilisé pour communiquer avec le
  PEPS ;
- la vitesse de communication est de **115200 bauds** ;
- les lignes reçues sont ajoutées dans un tampon circulaire ;
- la LED est basculée à chaque réponse PEPS correcte ;
- une réponse est considérée valide uniquement lorsqu'elle se termine par
  une fin de ligne `LF` (`\n`) ;
- si aucune ligne n'est reçue avant 500 ms, le programme affiche un timeout.

## Câblage

La communication utilise les broches Arduino de la carte.

| ThingSAT / Nucleo | PEPS | Fonction |
| --- | --- | --- |
| D5 / PB6 / TX | D2 / RX | Envoi des PING |
| D4 / PB7 / RX | D8 / TX | Réception des réponses |
| GND | GND | Référence commune |
| 5V | VCC | Alimentation, selon les besoins du PEPS |

## Compilation et téléchargement

Depuis WSL, avec le dépôt monté sous `/mnt/d` :

```bash
cd "/mnt/d/THEO/ce26/riot_modules_ce26/tests/test_uart_peps"

BOARD=nucleo-l432kc-protoseed \
RIOTBASE="$HOME/github/RIOT-OS/RIOT" \
make -j8 flash term
```

## Lecture du port série

RIOT peut ouvrir automatiquement le terminal USB via `make term`.

```bash
make term
```

Sous Linux ou WSL, rechercher le périphérique USB de la carte :

```bash
ls /dev/ttyACM*
```

Avec `tio` :

```bash
tio -b 115200 /dev/ttyACM0
```

## Nettoyage

Supprimer les fichiers de compilation générés :

```bash
make clean
```