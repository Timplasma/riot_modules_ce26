# Console de test PEPS

Cette application RIOT transforme la carte `nucleo-l432kc-protoseed` en
console interactive pour piloter et interroger le module PEPS.

## Fonctionnement

La console USB de la carte utilise `UART_DEV(0)` et affiche les commandes
envoyées au PEPS ainsi que ses réponses. La liaison avec le PEPS passe par
`UART_DEV(1)` / USART1, à **115200 bauds**.

Une fois le firmware lancé, ouvrez le terminal série et tapez `help` pour
afficher les commandes disponibles :

| Commande | Fonction |
| --- | --- |
| `status` | Lire l'état logique de SOLAR, PAYLOAD et DISCHARGE |
| `tm` ou `telemetry` | Demander et afficher la télémétrie PEPS |
| `passivate solar` | Passiver SOLAR |
| `passivate payload` | Passiver PAYLOAD |
| `passivate discharge` | Passiver DISCHARGE |
| `passivate all` | Passiver successivement SOLAR, PAYLOAD et DISCHARGE |
| `reset <cible>` | Réinitialiser `solar`, `payload`, `discharge` ou `all` |
| `arm <cible>` | Envoyer l'étape ARM |
| `confirm <cible>` | Envoyer l'étape CONFIRM |
| `execute <cible>` | Envoyer l'étape EXECUTE |
| `raw <commande>` | Envoyer une commande ASCII brute, par exemple `raw STATUS` |

Les noms de cibles acceptés sont `solar`, `payload` et `discharge`. Les
commandes ne sont pas sensibles à la casse.

> **Attention :** `passivate` et `execute` commandent réellement les relais du
> PEPS. `passivate all` actionne les trois fonctions. Utilisez cette console
> uniquement sur le montage approprié et vérifiez les charges connectées avant
> d'envoyer ces commandes.

## UART et câblage

- Console USB de la carte : `UART_DEV(0)`, **115200 bauds**.
- Liaison PEPS : `UART_DEV(1)` / USART1, **115200 bauds**.
- D5 (PB6, TX) de la ThingSAT vers RX du PEPS.
- D4 (PB7, RX) de la ThingSAT depuis TX du PEPS.
- Relier également les masses (GND) des deux cartes.

## Prérequis WSL

Le dépôt RIOT doit être présent dans `$HOME/github/RIOT-OS/RIOT` et le
toolchain RIOT de la carte installé. Pour compiler et flasher depuis WSL, le
ST-LINK doit être accessible à WSL (par exemple via `usbipd-win` sous WSL 2).

## Compiler et flasher

Dans un terminal WSL, depuis le dossier de l'application :

```bash
cd "/mnt/d/THEO/ce26/riot_modules_ce26/tests/test_peps_shell" && \
BOARD=nucleo-l432kc-protoseed RIOTBASE="$HOME/github/RIOT-OS/RIOT" make -j 8 clean flash && \
tio -b 115200 -m INLCRNL /dev/ttyACM0
```

Le firmware démarre la console shell automatiquement après le flash.

## Écouter la console série

Repérer le port USB de la carte dans WSL :

```bash
ls /dev/ttyACM*
```

Puis se connecter au port (remplacer le nom si nécessaire) :

```bash
tio -b 115200 /dev/ttyACM0
```

Tapez `help` dans le terminal pour afficher l'aide. Pour quitter `tio`, utiliser
`Ctrl+T`, puis `q`. Si `tio` n'est pas installé :

```bash
sudo apt update
sudo apt install tio
```

## Nettoyer les fichiers de compilation

```bash
make clean
```
