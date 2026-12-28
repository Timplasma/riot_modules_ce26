# Gestion des clés LoRaWAN

*2026-12-16, mis à jour le 2026-12-28 avec la décision de l'équipe (§ 3). Ce document ne contient aucune clé.*

## 1. À quoi servent les clés

La carte émet en LoRaWAN avec une activation ABP. Son identité tient en trois valeurs, fixées dans le firmware :

| Valeur | Rôle | Si elle est connue d'un tiers |
|---|---|---|
| DevAddr | adresse de la carte sur le réseau (en clair dans chaque trame) | aucun risque à elle seule |
| NwkSKey | signature (MIC) des trames | il peut fabriquer de fausses trames, acceptées par le serveur réseau |
| AppSKey | chiffrement des données | il peut lire toutes les mesures |

Voir le Design file, § 4.1.

## 2. Où sont les clés

- Le fichier `apps/basic_mission/endpoints.c` inclut le fichier d'identité désigné par `ENDPOINTS_INC` : `endpoints_dev.inc` en développement, `endpoints_prod.inc` en production. Chaque fichier associe l'EUI d'un concentrateur LoRa (WM1302) à un DevAddr et à ses deux clés.
- **Les deux fichiers sont publics.** `endpoints_dev.inc` contient des clés de test. Quant à `endpoints_prod.inc`, `apps/basic_mission/.gitignore` l'exclut, mais il est suivi par git quand même : il est donc publié, avec les clés des vols précédents de ThingSAT.
- **La carte d'essai du labo figure dans `endpoints_dev.inc`, mais pas dans `endpoints_prod.inc`.** Avec `PROD=1` et le fichier par défaut, elle affiche `ERROR: no endpoint defined for SX130x EUI` et n'émet rien.

## 3. Décision de l'équipe (2026-12-28) : les clés restent publiques

L'équipe ne change pas les clés et ne retire aucun fichier du dépôt. **Les clés utilisées par UNANO sont publiques, et c'est assumé.**

**Ce que cela implique** :
- **Confidentialité** : n'importe qui peut déchiffrer les trames et lire les mesures. Pour les données d'un ballon (position, capteurs, énergie), c'est acceptable.
- **Authenticité** : n'importe qui peut fabriquer une trame avec un MIC valide. Comme le serveur réseau ne vérifiera pas le compteur de trames ([04_Segment_sol.md](04_Segment_sol.md) § 2), il l'accepterait. **Un `MIC OK` prouve donc qu'une trame n'est pas abîmée, mais plus qu'elle vient de notre carte.** En cas de valeurs incohérentes pendant le vol, envisager une trame forgée.
- **Intégrité radio** : elle reste assurée. Une trame abîmée en route est rejetée par le CRC radio et par le MIC.

**Ce qu'il faut faire pour le vol** :
1. **Choisir le fichier d'identité**, qui doit contenir l'EUI du WM1302 de vol :
   - soit compiler avec `ENDPOINTS_INC=endpoints_dev.inc`, si la carte de vol y figure ;
   - soit ajouter l'EUI de la carte de vol à `endpoints_prod.inc`, avec un DevAddr et des clés.
2. **Vérifier au démarrage** (console de test) la ligne `INFO: endpoint with devaddr=… defined for SX130x EUI`.
3. **Déclarer les mêmes valeurs sur le serveur réseau** : DevAddr, NwkSKey, AppSKey ([04_Segment_sol.md](04_Segment_sol.md) § 2).
4. **Le dire dans les documents du projet** : les clés sont publiques, et les données ne sont pas confidentielles.

## 4. Si un autre vol demande des clés secrètes

Pour mémoire, la procédure à suivre dans ce cas :
1. Générer deux clés avec `openssl rand -hex 16`, et choisir un DevAddr libre sur le serveur réseau.
2. Écrire le fichier d'identité **hors du dépôt** (droits `chmod 600`), en copiant la structure de `endpoints_dev.inc`.
3. Compiler avec `ENDPOINTS_INC=<chemin du fichier>`.
4. Partager les clés par un canal sûr (en personne, ou un gestionnaire de mots de passe), jamais par messagerie ouverte ni dans le dépôt.

## 5. Ce qui n'est jamais chiffré

Même avec des clés secrètes, l'en-tête LoRaWAN (DevAddr, FCnt, FPort) circule en clair. La trame **APRS AX.25** n'est pas chiffrée du tout : elle donne la position du ballon en texte, à tout récepteur. C'est le principe d'APRS.
