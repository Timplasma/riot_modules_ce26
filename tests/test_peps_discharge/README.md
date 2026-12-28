# Test de passivation DISCHARGE (K3)

Cette application RIOT automatise un test de la séquence de passivation
DISCHARGE du module PEPS, depuis une carte `nucleo-l432kc-protoseed`.

## Fonctionnement

Au démarrage, l'application initialise l'UART de communication, puis attend
10 secondes. Elle envoie ensuite les commandes `STATUS`, `ARM DISCHARGE`,
`CONFIRM DISCHARGE` et `EXECUTE DISCHARGE`, en vérifiant les réponses `OK` et
l'état `STATE DISCHARGE PASSIVATED`. Elle maintient cet état pendant 4 secondes,
puis envoie `RESET DISCHARGE` et vérifie le retour à l'état `NORMAL`.

La LED de la carte clignote pendant le délai de démarrage et reste allumée
après la séquence de passivation. Le test se termine ensuite en attente ; un
reset de la carte le relance.

> **Attention :** ce test commande réellement le relais bistable DISCHARGE
> (K3), puis le réinitialise. Utilisez-le uniquement sur le montage de test
> approprié et vérifiez le câblage et les charges connectées avant de le lancer.

## UART et câblage

- Console USB de la carte : `UART_DEV(0)` (`printf`/`puts`), **115200 bauds**.
- Liaison PEPS : `UART_DEV(1)` / USART1, **115200 bauds**.
- Sur la ThingSAT, D5 (PB6, TX) transmet vers RX du PEPS ; D4 (PB7, RX) reçoit
  depuis TX du PEPS.
- Relier également les masses (GND) des deux cartes.

## Prérequis WSL

Le dépôt RIOT doit être présent dans `$HOME/github/RIOT-OS/RIOT` et le
toolchain RIOT de la carte installé. Pour compiler et flasher depuis WSL, le
ST-LINK doit être accessible à WSL (par exemple via `usbipd-win` sous WSL 2).

## Compiler et flasher

usbipd.exe list
usbipd.exe attach --wsl --busid <BUSID_THINGSAT>

Dans un terminal WSL, depuis le dossier de l'application :

```bash
cd "/mnt/d/THEO/ce26/riot_modules_ce26/tests/test_peps_discharge" && \
BOARD=nucleo-l432kc-protoseed RIOTBASE="$HOME/github/RIOT-OS/RIOT" make -j 8 clean flash && \
tio -b 115200 -m INLCRNL /dev/ttyACM0
```

Le programme démarre automatiquement après le flash. Connectez la carte PEPS
avant de lancer le test ; les commandes commenceront après le délai de 10 s.

## Écouter la console série

Repérer le port USB de la carte dans WSL :

```bash
ls /dev/ttyACM*
```

Puis ouvrir la console (remplacer le nom du périphérique si nécessaire) :

```bash
tio -b 115200 /dev/ttyACM0
```

Pour fermer `tio`, utiliser `Ctrl+T`, puis `q`. Si `tio` n'est pas installé :

```bash
sudo apt update
sudo apt install tio
```

Les traces du test apparaissent sur cette console USB. L'UART vers le PEPS
est un port distinct et n'est pas la console affichée par `tio`.

## Nettoyer les fichiers de compilation

```bash
make clean
```
