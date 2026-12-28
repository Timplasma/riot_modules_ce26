# Test du MCP9808

Cette application RIOT permet de tester un capteur de température **MCP9808**
connecté en I2C. Elle initialise le capteur, vérifie son identité, puis affiche
la température en degrés Celsius toutes les secondes.

Le test utilise :

- le bus I2C 0 ;
- l'adresse I2C `0x18` ;
- le module RIOT `mcp9808` ;
- le module RIOT `ztimer_msec`.

## Matériel

Pour la carte `nucleo-l432kc-protoseed`, le bus I2C 0 correspond à I2C1 :

| MCP9808 | Carte |
| --- | --- |
| VCC | 3V3 |
| GND | GND |
| SCL | PA9 |
| SDA | PA10 |

## Prérequis

Le fichier `Makefile` utilise par défaut :

- la carte `nucleo-l432kc-protoseed` ;
- le dossier `RIOTBASE` situé dans `$HOME/github/RIOT-OS/RIOT`.

## Compilation et téléchargement

Depuis la racine du dépôt :

```bash
cd tests/test_mcp9808
make -j8 flash term
```

Pour préciser explicitement la carte et le chemin vers RIOT :

```bash
BOARD=nucleo-l432kc-protoseed \
RIOTBASE="$HOME/github/RIOT-OS/RIOT" \
make -j8 flash term
```

## Fonctionnement

L'initialisation lit les registres d'identification du MCP9808 :

- identifiant fabricant `0x0054` ;
- identifiant de périphérique `0x0400`.

Si ces deux valeurs sont correctes, l'initialisation réussit. Dans la boucle
principale, le programme lit ensuite la température en centièmes de degré
Celsius et l'affiche avec deux décimales.

## Nettoyage

Pour supprimer les fichiers de compilation générés :

```bash
make clean
```