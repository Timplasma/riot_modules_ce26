# Test du MPU-6050

Cette application RIOT permet de tester un capteur **MPU-6050** connecté en I2C.
Elle initialise le capteur, puis affiche en continu :

- les accélérations selon les axes X, Y et Z en m/s² ;
- les angles cumulés selon les axes X, Y et Z en degrés ;
- les vitesses angulaires selon les axes X, Y et Z en degrés/seconde.

Le test utilise le bus I2C 0, l'adresse I2C `0x68` et le module RIOT
`mpu6050` du dossier modules.

## Matériel

Pour la carte `nucleo-l432kc-protoseed`, le bus I2C 0 correspond à I2C1 :

| MPU-6050 | Carte |
| VCC | 3V3 |
| GND | GND |
| SCL | PA9 |
| SDA | PA10 |

La broche AD0 du MPU-6050 doit être reliée à la masse pour utiliser l'adresse
`0x68`. Si AD0 est reliée à 3,3 V, l'adresse devient `0x69`, mais cette
adresse n'est pas utilisée par le test actuel.


## Prérequis

Le fichier `Makefile` utilise par défaut :

- la carte `nucleo-l432kc-protoseed` ;
- le dossier `RIOTBASE` situé dans `$HOME/github/RIOT-OS/RIOT`.

## Compilation et téléchargement

Depuis la racine du dépôt :

```bash
cd tests/test_mpu6050
make -j8 flash term
```

Pour préciser explicitement la carte et le chemin vers RIOT :

```bash
BOARD=nucleo-l432kc-protoseed \
RIOTBASE="$HOME/github/RIOT-OS/RIOT" \
make -j8 flash term
```

## Nettoyage

Pour supprimer les fichiers de compilation générés :

```bash
make clean
```