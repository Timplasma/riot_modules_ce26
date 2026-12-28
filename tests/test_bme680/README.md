# Test du BME680 sur Nucleo ProtoSEED

Cette application RIOT teste le capteur environnemental **BME680** intégré à la
carte `nucleo-l432kc-protoseed`. Elle affiche toutes les secondes :

- la température en degrés Celsius ;
- la pression atmosphérique en hPa ;
- l'humidité relative en pourcentage.

Le BME680 utilise le bus I2C0 à l'adresse **`0x76`**. Au démarrage, le module
`bme680_protoseed` réalise une calibration initiale à partir du MCP9808 intégré
à la carte et d'une pression de référence.

## Matériel

Le capteur BME680 est directement soudé sur la carte ProtoSEED : aucune
connexion externe n'est nécessaire.

| Signal | Broche |
| --- | --- |
| I2C / SCL | PA9 |
| I2C / SDA | PA10 |

Le bus I2C correspond à `I2C1` au niveau STM32 et est exposé par RIOT sous
l'identifiant `I2C_DEV(0)`.

## Compilation et téléchargement

Depuis la racine du dépôt :

```bash
cd tests/test_bme680
make -j8 flash term
```

Pour fournir explicitement la carte et le chemin vers RIOT :

```bash
BOARD=nucleo-l432kc-protoseed \
RIOTBASE="$HOME/github/RIOT-OS/RIOT" \
make -j8 flash term
```

Depuis un terminal WSL utilisant ce dépôt :

```bash
cd "/mnt/d/THEO/ce26/riot_modules_ce26/tests/test_bme680"

BOARD=nucleo-l432kc-protoseed \
RIOTBASE="$HOME/github/RIOT-OS/RIOT" \
make -j8 flash term
```

## Fonctionnement

Au démarrage, le programme attend 500 ms puis initialise le BME680.

La calibration initiale :

1. lit la température de référence avec le MCP9808 ;
2. effectue une première mesure du BME680 ;
3. calcule un décalage pour la température ;
4. applique une pression de référence initiale de **1003,70 hPa** (celle du lieu du décollage) ;
5. affiche les valeurs corrigées toutes les secondes.

Si le MCP9808 n'est pas détecté ou ne répond pas, la température du BME680
reste brute : le décalage thermique vaut alors `0,00 °C`.

## Nettoyage

Pour supprimer les fichiers générés dans `bin/` :

```bash
make clean
```
