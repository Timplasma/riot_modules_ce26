# CubeSat RIOT Modules

CubeSat-related modules for RIOT

* [AioP13 ("Another implementation of PLAN-13" library) for satellite positioning and more](./modules/aiop13)

## Charge utile du ballon UNANO

Ce dépôt contient aussi le firmware de la charge utile du ballon UNANO (application `apps/basic_mission`, carte `nucleo-l432kc-protoseed` avec une passerelle LoRa WM1302).

- **Pour reprendre le projet : [docs/00_Passation.md](docs/00_Passation.md)**, puis le sommaire [docs/README.md](docs/README.md). Les sigles sont expliqués dans [docs/08_Glossaire.md](docs/08_Glossaire.md).
- Choix de conception et justifications : [Design_file.md](Design_file.md) ; budgets : [Budget_Liaison.md](Budget_Liaison.md) (liaison radio) et [Budget_Donnees.md](Budget_Donnees.md) (données).
- Compilation, essais radio et démo de 3 minutes : [tests/test_telemetry_v2/README.md](tests/test_telemetry_v2/README.md).
- Les clés LoRaWAN présentes dans ce dépôt sont **publiques** : les trames ne sont pas confidentielles.
