# Guide utilisateur — LibreRVAC sr8730

Firmware alternatif pour l'aspirateur robot **Samsung Navibot SR8730**
(même carte mère que les SR8750/8751/8855 — voir `docs/teardown/`).

## 1. Mise en route

1. **Ne jamais appliquer de 5 V** sur les entrées du PIC32 : logique **3,3 V**.
2. Ne brancher aucun câble USB standard dans les ports « USB » du robot :
   ce sont des **UART** (VCC/RX/TX/GND), pas de l'USB.
3. Batterie 14,4 V branchée (connecteur 4 broches du compartiment batterie).
4. Allumage : bouton power du robot ou bouton **power de la télécommande IR**.

## 2. Flasher le firmware

1. Compiler et tester sur PC : `make test` (obligatoire, règle du projet),
   puis `make` → `dist/firmware.hex`.
2. Souder un header sur le **petit** port « JTAG » 2×5 de la carte mère
   (photos 09–11 de `docs/teardown/`) — c'est en réalité l'**ICSP** du
   PIC32MX360F256L. **Ne pas confondre** avec le JTAG 2×8 près du TCC8300
   (photo 14), qui est celui du SoC Linux.
3. Flasher avec un PICkit 3/4 (ICSP : MCLR/VDD/VSS/PGD2/PGC2).

## 3. Dialogue avec le robot (protocole CORD)

Brancher le port « USB » du dessus (UART 3,3 V, auto-détection de baud) :
le robot parle **CORD** — JSON sur UART, paquets séparés par `0x1E`.

Commandes (`{"c":"..."}`) :

| Commande | Effet |
|---|---|
| `{"c":"motor","motor":"wheel left","throttle":0.5}` | moteur brut (roues, brosses, aspiration) |
| `{"c":"move","length":1.0}` / `{"c":"move","length":0.5,"radius":0.3}` | déplacement asservi (m) / arc |
| `{"c":"beep","pitch":440,"duration":0.1,"volume":0.5}` | bip |
| `{"c":"position"}` | pose odométrique `{"c":"position","x":..,"y":..,"theta":..}` |
| `{"c":"clean"}` | démarrage du nettoyage (couverture + carte de session) |
| `{"c":"dock"}` | retour à la base (homing IR) |
| `{"c":"stop"}` / `{"c":"pause"}` | arrêt |
| `{"c":"map"}` | carte de la session : `map-begin` + `map-chunk` (hex) + `map-end` |
| `{"c":"pins"}` | **diagnostic** : état de toutes les broches (`pins` + `sensors`) |
| `{"c":"mux","n":0..6}` | **diagnostic** : sélectionne le récepteur IR n, rapporte `x` |

Événements reçus : `{"e":"bump"}`, `{"e":"cliff"}`, `{"e":"wheel-lift"}`,
`{"e":"move-finished"}` / `{"e":"move-aborted","reason":...}`, `{"e":"mode","mode":"..."}`,
`{"e":"docked"}`, `{"e":"remote","dir":N}`, `{"e":"sleep"}` / `{"e":"wake"}`,
`{"c":"position",...}`, infos périodiques (`info`, `bandwidth-*`).

La **télécommande IR** pilote aussi le robot : allumage/extinction (power),
démarrage du nettoyage (clean), retour à la base (dock) — le récepteur
concerné détermine l'action (mapping provisoire dans `params.h`, à calibrer).

## 4. Banc de test sans remonter le robot

La carte mère peut rester hors du châssis : alimentation 14,4 V sur le
connecteur batterie + port « USB » (UART CORD). Envoyer `{"c":"pins"}` pour
lire l'état des capteurs (encodeurs, chute, roues levées, IR dock, bumper,
adaptateur) et `{"c":"mux","n":N}` pour viser chaque récepteur IR avec la
télécommande — voir `docs/audit-hardware.md`.

Côté PC, le **jumeau numérique** rejoue un scénario de bout en bout contre le
vrai firmware : `make sim` (allumage IR → nettoyage → retour base →
extinction IR).

## 5. Dépannage

| Symptôme | Cause probable |
|---|---|
| Aucune réponse sur le port « USB » | Mauvais port (prendre celui du dessus), auto-baud : envoyer un `0x1E` ou une commande pour lancer la détection ; vérifier 3,3 V, RX↔TX croisés |
| Flash impossible | Mauvais pads : utiliser le 2×5 (ICSP du PIC32), pas le 2×8 (JTAG du TCC8300) |
| Le robot s'arrête brutalement | Capteur de chute ou roue levée déclenché (connecteurs mal branchés) → `{"c":"pins"}` |
| `move-aborted` « bumper » en boucle | Bumper pressé (montage) ou faisceau IR bumper débranché |
| La batterie semble vide aussitôt | Calibration batterie à faire (`docs/calibration.md`) |
| La télécommande ne répond pas | Mapping IR provisoire à calibrer (`params.h` `REMOTE_ACT_*`), vérifier `{"c":"pins"}` `irX` et `{"c":"mux","n":..}` |

## 6. Développement

Voir [`AGENTS.md`](../AGENTS.md) (build, tests, conventions) et
[`docs/plan.md`](plan.md) (feuille de route complète).
