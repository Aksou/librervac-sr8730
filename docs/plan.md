# Plan de développement — LibreRVAC sr8730

Objectif : mener le firmware à complétion — base temps-réel solide, **WiFi**, **cartographie permanente**, **navigation intelligente**.

Priorité retenue : **WiFi / appli de contrôle d'abord**, autonomie intelligente ensuite.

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

## Phase 0.5 — Assainissement & sécurité (P1, avant Phase 1) 🆕

Levier stratégique : rendre le MCU robuste **avant** d'y brancher le WiFi. Voir `docs/audit.md` §5 et §10.

| # | Tâche | Détail |
|---|-------|--------|
| 0.5.1 | `[x]` Activer le watchdog | `FWDTEN = ON`, postscaler `PS65536` (~2 s @ LPRC 32,768 kHz), kicker `ClearWDT()` en tête de `step()` (`main.c`). Test host `tests/test_watchdog.c` : le kicker tourne à chaque itération. |
| 0.5.2 | `[x]` Corriger `process_beep()` | `#ifndef __SDCC` retiré dans `cord_protocol.c` ; `atof` remplacé par un parseur décimal maison `parse_float()` (pas de soft-float libc sur cible `-mno-float`). Tests de régression dans `test_protocol.c`. |
| 0.5.3 | `[x]` Séparer HAL et protocole | Séparation déjà structurelle : `cord_hw.c` = couche callbacks, aucun registre PIC32 dans cordlib (vérifié + compile sur host). Documenté dans `cordlib/README.md`. |
| 0.5.4 | `[x]` Moderniser C11 | `_Static_assert` sur les tailles des buffers ring (cord_connection, cord_protocol, cord_sound). `stdint.h`/`stdbool.h` déjà systématiques (scan). Plus aucun `goto` hors jsmn vendored. |
| 0.5.5 | `[x]` Nettoyer cordlib/t/ | Tests Perl 6 supprimés (API morte) ; couverture assurée par le harnais host `tests/`. Noté dans `cordlib/README.md`. |
| 0.5.6 | `[x]` Audit capteurs hardware | `docs/audit-hardware.md` : encodeurs roues (RD8–RD11), 3 capteurs chute (RB8/RB10/RB11), lift roues (RD6/RD7), IR dock (RA14/RA15 + arrière RF6/RE8), **gyro CruizCore R1050K confirmé** (UART, alim PF7). Continuité physique restant à mesurer sur le robot. |

## Phase 1 — WiFi & contrôle à distance (P1, priorité porteur)

Deux pistes documentées ci-dessous ; décision d'implémentation après prototypage.

| # | Tâche | Détail |
|---|-------|--------|
| 1.1 | `[ ]` Étendre le protocole CORD | Nouvelles commandes : `{"c":"wifi"}`, `{"c":"map"}`, `{"c":"navigate"}`, `{"c":"dock"}`, `{"c":"pause"}` ; événements : position, batterie, carte partielle. Augmenter `PROTOCOL_BUFFER_SIZE`/`PROTOCOL_TOKENS` si besoin (budget RAM !). |
| 1.2 | `[ ]` Piste A — co-processeur WiFi/Linux | ESP32 / ESP8266 / RPi Zero W maître, relié au PIC32 par CORD (UART existant). Le co-processeur porte : WiFi, appli web/socket, carte en RAM, planification haut niveau. Le PIC32 reste temps-réel pur. **Recommandée** : zéro risque RAM/flash sur le PIC32, architecture d'origine du projet. |
| 1.3 | `[ ]` Piste B — WiFi sur le PIC32 | ESP8266 en commandes AT (ou SPI) directement sur l'UART/pins libres. Autonome mais très gourmand : pile TCP/IP + HTTP sur 32 Ko RAM. À réserver en fallback. |
| 1.4 | `[ ]` Application de contrôle minimale | Interface web/socket : joystick moteurs, start/stop nettoyage, retour dock, état batterie/capteurs, flux événements CORD. |
| 1.5 | `[ ]` Sécurité de la liaison | Watchdog de lien (si pas de commande pendant N s → arrêt moteurs), gestion déconnexion. |

## Phase 2 — Capteurs et odométrie (P1)

Prérequis de toute navigation intelligente.

| # | Tâche | Détail |
|---|-------|--------|
| 2.1 | `[x]` Lire les encodeurs de roues | `wheels.c` : décodage quadrature (scrutation dans `wheels_step()`, CN remplaçable plus tard) sur `PIN_WHEEL_*_ENCODER_1/2`, ticks signés via `cord_event_encoder`. Tests : `test_wheels.c`. |
| 2.2 | `[x]` Odométrie | `odometry.c` (nouveau) : intégration différentielle (cap au point milieu) avec `WHEEL_GAP`/`WHEEL_RADIUS`/`WHEEL_ENCODER_TICKS_PER_REV` de `params.h` (à calibrer, `docs/calibration.md`). Commande CORD `position`. Tests : `test_odometry.c`. |
| 2.3 | `[x]` Lire les capteurs de chute | `sensors_step()` : `PIN_SENSOR_BOTTOM_*` (debounce 20 ms) → arrêt de tous les moteurs + événement `cliff`. Tests : `test_sensors.c`. |
| 2.4 | `[x]` Lire les capteurs de roue soulevée | `PIN_WHEEL_LIFT_*` → arrêt de la roue concernée + événement `wheel-lift`. |
| 2.5 | `[x]` Lire les récepteurs IR dock | `dock_ir_get()` + événement `dock-ir` sur changement : base du homing (3.4). |
| 2.6 | `[~]` Driver IMU (présent : CruizCore R1050K, 0.5.6) | `imu.c` : alim `PIN_ACCELGYRO_POWER` OK, `imu_get_yaw_rate()` interface prête. Reste : pins UART + baud à mesurer sur le robot, puis parser dans `imu_step()` et fusion dans l'odométrie. |
| 2.7 | `[x]` Asservissement vitesse roues | Vrai PI par roue dans `cord_wheels_step()` (retour encodeurs, anti-windup, saturation) à la place du placeholder. |

## Phase 3 — Navigation intelligente (P2)

| # | Tâche | Détail |
|---|-------|--------|
|3.1 | `[x]` Remplacer `cord_move`/`cord_move_arc` | `navigation.c` : vraie trajectoire asservie en distance/cap via odométrie (contrôleur P sur `cord_set_speed_goal`/`cord_set_turn_goal`, PI roues dans `cord_wheels_step` actif en permanence), `move-finished`/`move-aborted` fiables. `cord_move`/`cord_move_arc` délèguent par callbacks. Tests : `test_navigation.c`. |
| 3.2 | `[x]` Réactions sécurité intégrées | Bumper, chute, roue soulevée, surintensité → `cord_stop_moving()` + événement CORD (`cord_event_bumper` complété) ; `navigation_step()` annule le move en cours (`move-aborted`) et enfonce un recul en mode WORKING. |
| 3.3 | `[x]` Stratégie de couverture | Spirale (carrée, côtés croissants) puis boustrophedon (lignes + 180° alternés) dans `navigation.c`, commande CORD `clean` ; recul après choc puis reprise. Wall-following reporté (co-processeur, Phase 1). |
| 3.4 | `[x]` Homing / retour au dock | Recherche par rotation jusqu'au signal IR dock, approche avec correction gauche/droite, fin sur `is_docked()` ; déclenché sur batterie < `NAV_BATTERY_LOW` ou commande `dock` ; timeout 30 s. Événement `docked`. |
| 3.5 | `[x]` Machine de modes | `cord_set_mode()` dans cordlib : quitter WORKING/DOCKING arrête les roues, événement `{"e":"mode",...}` à chaque transition ; commandes CORD `clean`/`dock`/`stop`/`pause`. |

## Phase 4a — Cartographie de session (P2) ✅

Découpe retenue : version intermédiaire **sans WiFi ni stockage externe** — la carte vit en RAM pendant la session en cours uniquement. Dépend des phases 2 + 3 (faites).

| # | Tâche | Détail |
|---|-------|--------|
| 4a.1 | `[x]` Modèle de carte | `map.c` : grille d'occupation en RAM (10 cm/cellule, 2 bits/cellule) ; `MAP_GRID_W/H` dans `params.h` (100×100 ≈ 2,5 Ko), `_Static_assert` sur `MAP_RAM_BUDGET`. |
| 4a.2 | `[x]` Fusion carte + odométrie | `map_step()` (appelé depuis `step()`) marque la cellule courante `CLEANED` si `MODE_WORKING`, ancrée sur la pose au `map_reset()` (début de nettoyage). Choc bumper → cellule `OBSTACLE`. Tests : `test_map.c`. |
| 4a.3 | `[x]` Sérialisation carte | Commande CORD `map` → `map_report()` : `map-begin` + `map-chunk` (hex, 48 o/chunk) + `map-end`, sur l'UART existant, sans WiFi. |
| 4a.4 | `[x]` Couverture intelligente intra-session | `cover_advance()` raccourcit chaque segment à `map_dist_to_cleaned()` : le robot ne repasse pas sur les cellules déjà nettoyées de la session. |

## Phase 4b — Cartographie permanente (P2, bloquée par la Phase 1)

Reportée à l'arrivée du co-processeur (piste A) ou d'une EEPROM externe (piste B) : la carte complète ne tient pas en flash interne.

| # | Tâche | Détail |
|---|-------|--------|
| 4b.1 | `[ ]` Stockage — décision retenue | **Hybride** : settings/calibration (odométrie, seuils batterie) en **flash interne NVM** du PIC32 (writer/lecteur NVM à écrire, zone réservée en fin de flash) ; **carte complète sur le co-processeur** (piste A) ou **EEPROM I2C/SPI externe** (piste B). |
| 4b.2 | `[ ]` Persistance inter-sessions | Sauvegarde auto en fin de nettoyage / batterie faible ; restauration au boot. |

## Phase 5 — Finalisation (P3)

| # | Tâche | Détail |
|---|-------|--------|
| 5.1 | `[x]` Mode basse consommation | `power.c` : entrée en `MODE_SLEEPING` coupe PWM (Timer3) + ADC, événements `sleep`/`wake`, réveil sur power IR / front de détection base. Conso < 1 mA à mesurer au banc. Tests : `test_power.c`. |
| 5.2 | `[ ]` Calibration assistée | Procédure guidée (encodeurs, batterie, boussole) via CORD, stockée en NVM. |
| 5.3 | `[ ]` Télémétrie complète | Batterie, capteurs, position, carte — flux périodique vers l'appli. |
| 5.4 | `[x]` Documentation utilisateur | `docs/user-guide.md` : flash ICSP, protocole CORD (commandes/événements), télécommande IR, diagnostic `pins`/`mux`, dépannage ; lié depuis le README. |
| 5.5 | `[~]` CI durcie & banc de test | **Jumeau numérique livré** `sim/` (host : monde virtuel + horloge virtuelle, vrai firmware linké) — `make sim` + job CI `sim` : scénario E2E vert (allumage IR télécommande → clean (carte 4a) → retour base → extinction IR). Reste : job `test-flash` hardware + badge de couverture dans le README. |

---

## Pistes d'implémentation détaillées

### WiFi

**Piste A — co-processeur WiFi/Linux (recommandée)**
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
| Co-processeur (piste A) | Illimitée (SD/RAM) | Oui | Faible côté PIC32 | **Carte complète si piste A** |

### Navigation intelligente

- Minimum viable : odométrie encodeurs + couverture boustrophedon + homing IR dock.
- Niveau suivant : IMU (gyro) pour corriger la dérive angulaire, mur-following, évitement dynamique.
- Ambitieux (hors scope PIC32 seul) : SLAM sur le co-processeur (lidar ou caméra) — le PIC32 n'exécute que les consignes de trajectoire.

## Suivi

Cocher les cases au fur et à mesure. Toute tâche commencée passe en `[~]`, terminée en `[x]` avec le commit/PR associé.

### Suivi par issues

Le tracker d'issues GitHub du dépôt est indisponible dans l'environnement courant (API de mutation 403). En attendant, le suivi par phase est assuré par les fichiers dans **`docs/issues/`** (un fichier Markdown par phase, même format qu'une issue GitHub : titre, description, checklist, labels). Dès que le tracker GitHub sera réactivé, ces fichiers seront convertis en issues réelles.
