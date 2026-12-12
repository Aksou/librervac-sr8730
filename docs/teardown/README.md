# Démontage Samsung Navibot SR8855 (famille SR8730)

Documentation réalisée à partir du démontage réel d'un **Samsung Navibot SR8855**
(même PCB que les SR8730 / SR8750 / SR8751 — Samsung a réutilisé la carte mère sur
toute la série). Photos dans [`photos/`](photos/).

## Photos

| Fichier | Contenu |
|---|---|
| `01-dessous-sr8855.jpg` | Dessous du robot : roues, brosse centrale jaune, brosses latérales, vis périphériques, étiquette modèle |
| `02-dessus-port-charge-mini-usb.jpg` | Dessus : contacts de charge centraux + **mini-USB de service** à côté |
| `03-demontage-underside-ouvert.jpg` | Capot inférieur retiré, intérieur exposé |
| `04-vis-dorees-roues.jpg` | Deux vis dorées à côté des roues (fixent les ensembles roue/moteur, pas le bumper) |
| `05-compartiment-batterie-clips.jpg` | Compartiment batterie : clips plastiques + connecteurs de câbles |
| `06-dessous-capote-exterieure.jpg` | Coque extérieure seule (logo SAMSUNG) |
| `07-dessus-camera-micro-usb.jpg` | Dessus : module caméra + **micro-USB** à côté |
| `08-carte-mere-dans-chassis.jpg` | Carte mère encore dans le châssis (gros QFP = PIC32MX360F256L au centre) |
| `09-pads-jtag-usb.jpg` | Gros plan : pads sérigraphiés **JTAG** (2 rangées) et **USB** (4 pads) |
| `10-wifi-test-jtag.jpg` | Gros plan : pads **WIFI TEST** (2×4, flèche = pin 1) et **JTAG** (2×5) |
| `11-jtag-usb-condensateurs.jpg` | JTAG (2×5) + USB (4 pads en ligne) + condensateurs 100 µF 16 V |
| `12-carte-boutons-dessus-camera.jpg` | Carte du panneau supérieur (désossée) : boutons, afficheur, **module caméra**, port USB |
| `13-carte-mere-desossee.jpg` | Carte mère complètement retirée, face composants (petit JTAG 2×5 visible, PIC32 au centre) |
| `14-jtag-2x8-vers-tcc8300.jpg` | **JTAG 2×8 (16 pads)** dont les pistes mènent au **TCC8300** (gros BGA « Telechips TCC8300 VS ») — vrai JTAG du SoC Linux |
| `15-dos-tcc8300-tp12-26.jpg` | Face soudures : TCC8300, test points TP12–TP26, R159/R160, C89/C94, IC23/IC25 |
| `16-dos-tp100-247-cruzcore-gyro.jpg` | Face soudures : rangées TP100–TP111 et TP200–TP247, composant **CruizCore R1050K** (gyroscope, pas une caméra) |

## Procédure de démontage (validée sur l'appareil)

1. Éteindre le robot, retirer le bac à poussière.
2. Retourner : retirer la brosse centrale (déclipser, 3 vis), les 2 brosses latérales.
3. Dévisser **toutes les vis du capot inférieur** (certaines sous patins/autocollants).
4. Compartiment batterie : dévisser le capot batterie, **débrancher la batterie en premier**.
5. Retirer les 2 vis + 2 pièces plastique de chaque côté du logement du bac.
6. **Bumper avant** : une fois toutes les vis retirées, il n'est tenu que par des
   clips plastiques latéraux + son faisceau de capteurs IR :
   - débrancher d'abord le connecteur du faisceau bumper sur la carte mère ;
   - faire glisser le bumper **vers l'avant** pour décrocher les ergots, puis soulever.
7. Retirer le capot supérieur (clips) → accès au châssis médian (**BODY MID**).
8. BODY MID : débrancher tous les câbles (batterie, moteurs de roues, bumper,
   capteurs de chute, contacts de charge, haut-parleur), retirer les **6 vis**,
   soulever le plateau verticalement (manuel de service Samsung : *« Remove the
   screws (6ea) and separate the BODY MID by lifting it up »*).

## Ports et connecteurs identifiés

| Emplacement | Sérigraphie / aspect | Rôle réel | Usage projet |
|---|---|---|---|
| Dessus, à côté caméra/contacts charge | **mini/micro-USB** | Port de **service/diagnostic** : UART du PIC32 (`PIN_CONNECTION_RX/TX`, `pinout.h:330-332`), protocole **CORD**. Pas de contrôleur USB derrière. | Communication série avec le firmware (commandes JSON), **pas de flash** |
| Compartiment batterie | connecteur 4 broches type **HXH/Molex** | **Alimentation batterie** 14,4 V + sonde température (thermistance). Aucun signal de données. | Ne rien y brancher d'autre que la batterie |
| Compartiment batterie | connecteur **10 broches** | Liaison interne **carte mère ↔ carte boutons du dessus** (le port USB du haut y est routé) | Point d'accès au même UART une fois ouvert |
| Carte mère | pads **« WIFI » / « WIFI TEST »** (empreinte 1×9 constatée physiquement ; pads de test 2×4 visibles en photo 10) | Connecteur d'origine pour **carte Linux/WiFi optionnelle** (`PIN_LEGACY_LINUX_BOARD_*`, `pinout.h:211-217`, RA9/RB9). Liaison ~**550400 bauds** (wiki LibreRVAC) | **Branchement prévu pour l'ESP32 co-processeur WiFi** (piste A du plan) |
| Carte mère, près du TCC8300 | pads **« JTAG » 2×8 (16 pads)** — photo 14 | **Vrai JTAG/EJTAG du TCC8300** (SoC ARM926EJ-S) | Hack du Linux embarqué (dump flash/RAM, boot custom) — piste exploratoire |
| Carte mère, près du PIC32 | pads **« JTAG » 2×5/2×6** — photos 9–11, 13 | **En réalité ICSP** du PIC32 — documenté par LibreRVAC : *« ICSP port is falsely marked as JTAG »*. Relié à PGC2/PGD2 (`ICESEL = ICS_PGx2`, `main.c:48`) | **Flash du firmware** avec PICkit/ICD |
| Carte mère | pads **« USB »** (4 pads en ligne) | UART VCC/RX/TX/GND du port USB du dessus | Alternative au port du dessus pour CORD |

Notes :
- Les empreintes (2×8, 1×9) sont plus grandes que le câblage réel : même PCB
  réutilisé sur toute la série, toutes les broches ne sont pas connectées.
- **Ne jamais appliquer de 5 V** sur les entrées du PIC32 (logique 3,3 V).
- Ne pas brancher de câble USB standard dans les ports « USB » : ce sont des UART.

## Puces identifiées (documentées ou non)

| Puce | Rôle | Documentation publique |
|---|---|---|
| **PIC32MX360F256L** (QFP) | MCU temps réel (moteurs, capteurs, sécurité) | ✅ Totale : LibreRVAC + ce dépôt |
| **Telechips TCC8300** (BGA, « VS 00AX-1NR-P0 ») | SoC ARM926EJ-S, Linux embarqué = « carte Linux » : navigation/caméra/cartographie haut niveau. **Pas de WiFi intégré** (Telechips vend le WiFi en module séparé TCMxxxx sur SDIO/USB). Dialogue avec le PIC32 via le connecteur « WIFI » (CORD, ~550400 bauds) | ❌ Identifié mais jamais hacké (wiki LibreRVAC : « decided not to use it »). Datasheets TCC83xx sous NDA. Port JTAG 2×8 = point d'entrée (photo 14) |
| **CruizCore R1050K** (Microinfinity) | **Gyroscope numérique** (pas une caméra), liaison série UART, trames `%CruizCore R1K...`. Correspond à `PIN_ACCELGYRO_POWER` dans `pinout.h` | ✅ Manuel public (Microinfinity). À intégrer côté PIC32 (odométrie inertielle, phase 2 du plan) |
| Caméra (panneau supérieur) | Module caméra séparé | ❌ Non documenté |

## Prochaines étapes matérielles

0. **Banc de test sans remonter la carte** : alim 14,4 V sur le connecteur batterie
   + port « USB » du dessus (UART CORD). Le firmware a un **mode diagnostic**
   (`diag.c`) : `{"c":"pins"}` dumpe l'état des broches, `{"c":"mux","n":N}`
   sélectionne chaque récepteur IR — voir `docs/audit-hardware.md`.
1. **Repérage au multimètre** des pads WIFI (VCC/GND/RX/TX) et JTAG (MCLR/VDD/VSS/PGD2/PGC2).
2. **Flash** : souder un header sur le **petit** port « JTAG » 2×5 (= ICSP du
   PIC32, photos 9–11), PICkit 3/4, flasher `dist/firmware.hex` après `make test`
   vert (règle du projet). Ne pas confondre avec le JTAG 2×8 du TCC8300.
3. **WiFi** : ESP32 en UART 3,3 V sur les pads WIFI (RX↔TX croisés, GND commun),
   protocole CORD côté ESP32 (voir `docs/plan.md` §1.2, piste A recommandée).

## Références externes

- [iFixit — Samsung NaviBot SR8855 disassembly](https://www.ifixit.com/Guide/Samsung+NaviBot+SR8855+disassembly/15522)
- [Manuel de service Samsung SR8855 (PDF iFixit)](https://www.ifixit.com/Document/AjRKSpc2Q6HtOEhI/disass.pdf) — étape BODY MID : 6 vis
- [Wiki LibreRVAC — SR8730/8750/8751](https://librervac.org/Samsung_Navibot_SR8730,_SR8750,_SR8751) — « JTAG » = ICSP, baud Linux↔PIC 550400
- [Mémoire TalTech LibreRVAC](https://digikogu.taltech.ee/en/Download/6e438e93-2137-4a84-8134-2c50250c205b) — compartiment batterie : port 10 broches vers la carte boutons
- Forums RobotReviews : teardown SR8845/SR8855, connecteurs BN36/BN37 « USB » non standard
