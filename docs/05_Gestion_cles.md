# Gestion des clés LoRaWAN

*2026-12-16. Ce document ne contient aucune clé, et ne doit jamais en contenir.*

## 1. Ce qu'il faut protéger

La carte émet en LoRaWAN avec une activation ABP. Son identité tient en trois valeurs, fixées dans le firmware :

| Valeur | Rôle | Si elle est connue d'un tiers |
|---|---|---|
| DevAddr | adresse de la carte sur le réseau (en clair dans chaque trame) | aucun risque à elle seule |
| NwkSKey | signature (MIC) des trames | **il peut fabriquer de fausses trames acceptées par le serveur** |
| AppSKey | chiffrement des données | **il peut lire toutes les mesures** |

Voir le Design file, § 4.1.

## 2. Où sont les clés aujourd'hui

- Le fichier `apps/basic_mission/endpoints.c` inclut le fichier d'identité désigné par `ENDPOINTS_INC` : `endpoints_dev.inc` en développement, `endpoints_prod.inc` en production. Chaque fichier associe l'EUI d'un concentrateur LoRa à un DevAddr et à des clés.
- **`endpoints_dev.inc`** contient des clés de test **publiques**. Elles servent au banc et aux essais radio, jamais au vol.
- **Constat** : `apps/basic_mission/.gitignore` exclut `endpoints_*.inc`, mais ces deux fichiers sont malgré tout suivis par git. `endpoints_prod.inc` est donc **publié dans le dépôt public**, avec les clés des vols précédents de Thingsat, et ce depuis plusieurs versions.

**Conséquence** : toute clé présente dans le dépôt, ou dans son historique, doit être considérée comme connue de tous. Il ne faut pas la réutiliser pour le vol UNANO.

## 3. Procédure proposée pour le vol

1. **Créer une identité neuve pour le vol** :
   ```bash
   openssl rand -hex 16   # NwkSKey
   openssl rand -hex 16   # AppSKey
   ```
   Choisir le DevAddr en accord avec le serveur réseau : TTN impose une plage d'adresses ; avec ChirpStack, n'importe quelle adresse libre convient.
2. **Écrire le fichier d'identité hors du dépôt**, par exemple `~/secrets/endpoints_vol.inc`, en copiant la structure de `endpoints_dev.inc` : EUI du WM1302 de vol, DevAddr, clés. Droits restreints : `chmod 600`.
3. **Compiler en le désignant** :
   ```bash
   make clean
   make BOARD=nucleo-l432kc-protoseed ENABLE_GPS=0 PROD=1 GPS_I2C_ENABLE=1 \
        ENDPOINTS_INC=$HOME/secrets/endpoints_vol.inc -j 8 flash
   ```
4. **Déclarer les mêmes valeurs sur le serveur réseau** ([04_Segment_sol.md](04_Segment_sol.md) § 2).
5. **Partager les clés par un canal sûr** : en personne, ou dans un gestionnaire de mots de passe partagé. Jamais par messagerie ouverte, par courriel en clair, dans un ticket ou dans une capture d'écran.
6. **Après le vol** : changer les clés si l'on soupçonne une fuite, et avant tout autre vol.

## 4. Décisions à prendre avec l'équipe

- **Retirer `endpoints_prod.inc` du suivi git** (`git rm --cached`), pour que le `.gitignore` s'applique enfin, et le remplacer par un modèle sans clés (`endpoints_prod.inc.example`). Les anciennes clés resteraient dans l'historique : c'est pourquoi on ne les réutilise pas (§ 2), plutôt que de réécrire l'historique d'un dépôt partagé.
- Désigner la personne qui détient le fichier d'identité de vol et le compte du serveur réseau.
- Interdire les clés de développement en production : avec `PROD=1`, le firmware utilise par défaut `endpoints_prod.inc` ; pour le vol, toujours passer `ENDPOINTS_INC`.

## 5. Ce qui n'est pas chiffré

Même avec des clés secrètes, l'en-tête LoRaWAN (DevAddr, FCnt, FPort) circule en clair. La trame **APRS AX.25** n'est pas chiffrée du tout : elle donne la position du ballon en texte, à tout récepteur. La position est donc publique, par choix (c'est le principe d'APRS).
