# Plan de développement — LibreRVAC sr8730

Objectif : mener le firmware à complétion — base temps-réel solide, **navigation intelligente**, **WiFi**, **cartographie permanente**.

**Ordre d'exécution retenu (décision porteur)** : `0 ✅ → 0.5 → 2 → 3 → 5 → 1 → 4`. La **Phase 1 (WiFi) est dépriorisée** ; la **Phase 4 (cartographie permanente) passe en dernière**, après la Phase 5 et la Phase 1. Les numéros de phase restent des identifiants stables (liés aux fichiers `docs/issues/phase-*.md`) — l'ordre ci-dessus est l'ordre de réalisation.

Légende : `[ ]` à faire · `[~]` en cours · `[x]` fait · `P1/P2/P3` priorité (P1 = bloquant pour la suite).

---

## Phase 0 — Fondations build & test (P1) ✅

| # | Tâche | Détail |
|---|-------|--------|
| 0.1 | `[x]` Créer le `Makefile` racine | Build **XC32** croisé PIC32MX360F256L (`make`, `make package`) : sources racine + `cordlib/*.c` + `jsmn/jsmn.c`, flags `-fgnu89-inline`, sortie `.hex/.elf/.map`. La legacy plib Microchip (retirée des XC32 ≥ v1.40) est **vendored** dans `pic32libs/` (extraite de MPIDE 0150, voir `pic32libs/README.md`). |
| 0.2 | `[x]` Harnais de test host | `tests/` : stubs PIC32 (`tests/stubs/xc.h` simule TRIS/LAT/PORT/OC/ADC/timers/interruptions) + 6 suites gcc (`make test`) : motors, battery, charging, protocol CORD, bumper, uart. |
| 0.3 | `[x]` Fixer les bugs notés | `uart.c` : workaround `ticks = 0` supprimé + `min()` non-portable remplacé ; `timing.c` : `UpdateCoreTimer(FOSC/1000/2)` → `/1000` ; `main.c` : debounce dock sur front uniquement ; `bumper.c` : debounce réécrit (rejette les rebonds < 100 ms, latche proprement) ; `sensors.c` : shift 33 bits UB corrigé (`1ULL`, constante 33 bits en hexa). |
| 0.4 | `[x]` README sérieux | Architecture, build, flash, tests, lint, protocole CORD, CI, roadmap. |
| 0.5 | `[x]` CI GitHub Actions | `.github/workflows/ci.yml` : 4 jobs — `lint` (cppcheck), `test` (gcc host), `build` (XC32 via `usimd/setup-xc-action@v1`, artefacts .hex/.elf), `package` (tar.gz). |
| 0.6 | `[x]` Fix cordlib + vendor les dépendances | `cord_protocol.c` : `motor`/`move` étaient compilés hors cible (`#ifdef __SDCC`) — sur XC32 les commandes ne faisaient **rien**. `cordlib/`, `jsmn/` et `pic32libs/` sont désormais **vendored** (submodules supprimés) pour que le build et les fixes soient autonomes. Regression test dans `tests/test_protocol.c`. |

## Phase 0.5 — Assainissement & sécurité (P1, première phase active) 🔄

Levier stratégique : rendre le MCU robuste **avant** toute extension (WiFi comprise). Voir `docs/audit.md` §5 et §10.

| # | Tâche | Détail |
|---|-------|--------|
| 0.5.1 | `[ ]` Activer le watchdog | `FWDTEN = ON` + `SWDTEN` dans `main.c`, kicker (`ClearWDT()`) dans la boucle principale. **Sécurité #1** : un robot autonome ne doit jamais rester bloqué. Vérifier le postscaler (actuellement `PS1048576` — ajuster pour ~1-2 s). |
| 0.5.2 | `[ ]` Corriger `process_beep()` | Même bug que `motor`/`move` : encore `#ifndef __SDCC` dans `cordlib/cord_sound.c` (utilise `atof`). La commande `beep` est un no-op sur XC32. |
| 0.5.3 | `[ ]` Séparer HAL et protocole | `cord_hw.c` touche directement aux registres PIC32 — extraire une couche HAL propre pour rendre cordlib testable/portable. |
| 0.5.4 | `[ ]` Moderniser C11 | `stdint.h`/`stdbool.h` systématiques, `_Static_assert` sur les tailles de buffers, nettoyer les `goto` (39 occurrences). |
| 0.5.5 | `[ ]` Nettoyer cordlib/t/ | Tests Perl 6 obsolètes (API morte `hw_set_motor_utilization`) — supprimer ou porter sur le harnais host. |
| 0.5.6 | `[ ]` Audit capteurs hardware | Confirmé par le teardown (`docs/teardown/README.md`) : gyroscope **CruizCore R1050K** présent (photo 16, relié à `PIN_ACCELGYRO_POWER`) ; pads « WIFI » présents pour module WiFi. Reste à confirmer sur le robot : encodeurs roues câblés ? Récepteurs IR dock câblés ? (bloque Phase 2) |

## Phase 2 — Capteurs et odométrie (P1)

Prérequis de toute navigation intelligente.

| # | Tâche | Détail |
|---|-------|--------|
| 2.1 | `[ ]` Lire les encodeurs de roues | `wheels.c` : change-notice/interruptions sur `PIN_WHEEL_*_ENCODER_1/2`, comptage ticks, vitesse par roue. |
| 2.2 | `[ ]` Odométrie | `odometry.c` (nouveau) : intégration différentielle (avance + rotation) avec `WHEEL_GAP`/`WHEEL_RADIUS` de `params.h` (à calibrer). |
| 2.3 | `[ ]` Lire les capteurs de chute | `PIN_SENSOR_BOTTOM_*` (3 capteurs) : sécurité anti-chute, arrêt immédiat. |
| 2.4 | `[ ]` Lire les capteurs de roue soulevée | `PIN_WHEEL_LIFT_*` : arrêt des roues concernées. |
| 2.5 | `[ ]` Lire les récepteurs IR dock | `PIN_DOCKING_RECEIVER_LEFT/RIGHT` + `PIN_IR_RECEIVER_REAR_*` + `PIN_MID_RECEIVER_R` : base du homing. |
| 2.6 | `[ ]` Driver IMU | Gyroscope **CruizCore R1050K** confirmé présent (teardown photo 16) : trames `%CruizCore R1K...` en UART, via `PIN_ACCELGYRO_POWER` ; correction de la dérive angulaire. |
| 2.7 | `[ ]` Asservissement vitesse roues | Remplacer le placeholder `cord_set_speed_goal` par un vrai PI/PID sur consigne encodeurs. |

## Phase 3 — Navigation intelligente (P2)

| # | Tâche | Détail |
|---|-------|--------|
|3.1 | `[ ]` Remplacer `cord_move`/`cord_move_arc` | Vrais déplacements asservis en distance/angle via odométrie, événements `move-finished` fiables. |
| 3.2 | `[ ]` Réactions sécurité intégrées | Bumper, chute, roue soulevée, surintensité → arrêt + événement CORD (compléter `cord_event_bumper`). |
| 3.3 | `[ ]` Stratégie de couverture | Spirale puis boustrophedon (lignes), wall-following en secours. |
| 3.4 | `[ ]` Homing / retour au dock | Guidage par récepteurs IR dock + odométrie ; déclenché sur batterie faible ou commande. |
| 3.5 | `[ ]` Machine de modes | Activer `MODE_IDLE/WORKING/SLEEPING/DOCKING` de cordlib, transitions propres. |

## Phase 5 — Finalisation (P3)

| # | Tâche | Détail |
|---|-------|--------|
| 5.1 | `[ ]` Mode basse consommation | `MODE_SLEEPING` : périphériques arrêtés, réveil sur bouton/événement. |
| 5.2 | `[ ]` Calibration assistée | Procédure guidée (encodeurs, batterie, boussole) via CORD, stockée en NVM. |
| 5.3 | `[ ]` Télémétrie complète | Batterie, capteurs, position — flux périodique vers l'appli (via CORD ; l'appli WiFi arrive en Phase 1). |
| 5.4 | `[ ]` Documentation utilisateur | Flash, protocole CORD pour développeurs. |
| 5.5 | `[ ]` CI durcie | Ajouter job `test-flash` (smoke test sur hardware via banc de test) et badge de couverture dans le README. |

## Phase 1 — WiFi & contrôle à distance (P1, **dépriorisée** — après Phase 5)

**Décision retenue (porteur)** : on réutilise le **SoC Linux Telechips TCC8300** déjà soudé sur la carte mère et on soude un **module WiFi sur les pads « WIFI »** du PCB. L'ESP32 externe est dépriorisé (fallback). Voir `docs/teardown/README.md` (pads WIFI TEST, JTAG 2×8 du TCC8300).

| # | Tâche | Détail |
|---|-------|--------|
| 1.1 | `[ ]` Étendre le protocole CORD | Nouvelles commandes : `{"c":"wifi"}`, `{"c":"map"}`, `{"c":"navigate"}`, `{"c":"dock"}`, `{"c":"pause"}` ; événements : position, batterie, carte partielle. Augmenter `PROTOCOL_BUFFER_SIZE`/`PROTOCOL_TOKENS` si besoin (budget RAM !). |
| 1.2 | `[ ]` Piste A — TCC8300 embarqué (retenue) | Réutiliser le TCC8300 (ARM926EJ-S, Linux embarqué) présent sur la carte mère : **rétro-ingénierie** (JTAG 2×8 identifié en photo 14 du teardown, dump flash/RAM, boot custom) + **soudure d'un module WiFi** (SDIO/USB, famille TCMxxxx — Telechips ne livre pas le WiFi intégré) sur les pads « WIFI ». Liaison PIC32↔TCC8300 : CORD ~550400 bauds sur `PIN_LEGACY_LINUX_BOARD_*`. Le TCC8300 porte : WiFi, appli web/socket, planification haut niveau. Le PIC32 reste temps-réel pur. |
| 1.3 | `[ ]` Fallback — WiFi externe | ESP32/ESP8266/RPi Zero W en co-processeur externe sur UART (piste initialement recommandée, dépriorisée), ou ESP8266 en commandes AT directement sur le PIC32 (dernier recours : pile TCP/IP + HTTP sur 32 Ko RAM). |
| 1.4 | `[ ]` Application de contrôle minimale | Interface web/socket : joystick moteurs, start/stop nettoyage, retour dock, état batterie/capteurs, flux événements CORD. |
| 1.5 | `[ ]` Sécurité de la liaison | Watchdog de lien (si pas de commande pendant N s → arrêt moteurs), gestion déconnexion. |

## Phase 4 — Cartographie permanente (P2, **dernière phase** — après Phases 5 et 1)

| # | Tâche | Détail |
|---|-------|--------|
| 4.1 | `[ ]` Modèle de carte | Grille d'occupation (résolution 5–10 cm/cellule, bits par cellule), stockée en mémoire externe ou flash. |
| 4.2 | `[ ]` Stockage — décision retenue | **Hybride** : settings/calibration (odométrie, seuils batterie) en **flash interne NVM** du PIC32 (writer/lecteur NVM à écrire, zone réservée en fin de flash) ; **carte complète sur le TCC8300** (piste A, WiFi — Phase 1 faite) ou **EEPROM I2C/SPI externe** (fallback). |
| 4.3 | `[ ]` Sérialisation carte | Format compact binaire sur CORD (événements `map-chunk`), reconstruction côté appli. |
| 4.4 | `[ ]` Fusion carte + odométrie | Mise à jour des cellules visitées pendant le nettoyage ; recalage simple (pas de SLAM complet sur 32 Ko RAM). |
| 4.5 | `[ ]` Persistance inter-sessions | Sauvegarde auto en fin de nettoyage / batterie faible ; restauration au boot. |

---

## Pistes d'implémentation détaillées

### WiFi

**Piste A — TCC8300 embarqué + module WiFi soudé (retenue, décision porteur)**
- Hardware : SoC **Telechips TCC8300** déjà sur la carte mère (Linux embarqué) + module WiFi soudé sur les pads « WIFI » (SDIO/USB, ex. TCMxxxx).
- Prérequis : rétro-ingénierie du TCC8300 — JTAG 2×8 (photo 14 du teardown), dump flash/RAM, boot custom ; datasheets TCC83xx sous NDA.
- Liaison PIC32↔TCC8300 : CORD ~550400 bauds (`PIN_LEGACY_LINUX_BOARD_*`), architecture native du robot.
- Rôle du TCC8300 : WiFi, serveur web/WebSocket, stockage carte, planification haut niveau.
- Le PIC32 reste temps réel pur — zéro pression RAM/flash de ce côté.

**Piste A' — co-processeur WiFi/Linux externe (dépriorisée, fallback)**
- Hardware : ESP32 (~4 €, WiFi+BT, UART), ESP8266 (moins cher, moins puissant), ou RPi Zero W (Linux complet, appli riche).
- Liaison : UART existant (`PIN_CONNECTION_RX/TX`) — CORD est déjà le protocole.
- Rôle du co-processeur : WiFi, serveur web/WebSocket, stockage carte, planification haut niveau, envoi de commandes CORD haut niveau (`navigate`, `dock`).
- Rôle du PIC32 : temps réel inchangé (moteurs, capteurs, sécurité).
- Avantages : pas de pression RAM/flash sur le PIC32 ; appli riche ; mise à jour OTA du co-processeur.
- Inconvénients : coût + câblage ; dépendance au boot du co-processeur.

**Piste B — WiFi sur le PIC32**
- Hardware : ESP8266 (ESP-01) en commandes AT sur UART, ou module SPI.
- Contrainte : pile TCP/IP légère (ex. uIP) + HTTP — très serré sur 32 Ko RAM, probablement WebSocket exclu.
- Avantages : autonome, un seul board.
- Inconvénients : développement long, risque de blocage du temps réel, appli limitée.

### Cartographie permanente

| Option | Capacité | Persistance | Complexité | Recommandation |
|--------|----------|-------------|------------|----------------|
| Flash interne NVM (PIC32) | ~quelques Ko réservables | Oui | Moyenne (writer NVM, wear-leveling simple) | **Settings/calibration uniquement** |
| EEPROM I2C/SPI externe (ex. 24LC256) | 32 Ko | Oui | Faible | Carte si piste B |
| TCC8300 / co-processeur (piste A) | Illimitée (SD/RAM) | Oui | Faible côté PIC32 | **Carte complète si piste A** |

### Navigation intelligente

- Minimum viable : odométrie encodeurs + couverture boustrophedon + homing IR dock.
- Niveau suivant : IMU (gyro CruizCore R1050K) pour corriger la dérive angulaire, wall-following, évitement dynamique.
- Ambitieux (hors scope PIC32 seul) : SLAM sur le co-processeur (lidar ou caméra) — le PIC32 n'exécute que les consignes de trajectoire.

## Suivi

Cocher les cases au fur et à mesure. Toute tâche commencée passe en `[~]`, terminée en `[x]` avec le commit/PR associé.

### Suivi par issues

Le tracker d'issues GitHub du dépôt est indisponible dans l'environnement courant (API de mutation 403). En attendant, le suivi par phase est assuré par les fichiers dans **`docs/issues/`** (un fichier Markdown par phase, même format qu'une issue GitHub : titre, description, checklist, labels). Dès que le tracker GitHub sera réactivé, ces fichiers seront convertis en issues réelles.
