# LibreRVAC sr8730 — Instructions agent

Firmware alternatif GPLv3 pour l'aspirateur robot **Samsung SR8730**.
Firmware d'origine du projet : [LibreRVAC](https://github.com/LibreRVAC).

## Cible hardware

- MCU : **PIC32MX360F256L**, 80 MHz (`FOSC 80000000`, `FPB_DIV 1`, voir `settings.h`)
- Ressources : **256 Ko flash / 32 Ko RAM** — extrêmement serrées. Toute feature doit tenir dans le budget RAM.
- Compilateur : **MPLAB XC32** (Microchip, gcc-based). Obligatoire : `-fgnu89-inline` (sinon la plib legacy ne compile pas, voir `main.h`). Le Makefile cible `/opt/microchip/xc32/current` par défaut (`XC32_DIR` surchargeable).
- **Legacy plib** : Microchip ne la livre plus avec XC32 (retirée depuis v1.40). Elle est **vendored** dans `pic32libs/` (headers `plib.h` + `peripheral/*.h` + `libmchp_peripheral_32MX360F256L.a`), extraite de MPIDE 0150 — voir `pic32libs/README.md`. Le Makefile l'utilise par défaut (`PLIB_DIR` surchargeable).
- Pas de RTOS : boucle coopérative, callbacks enregistrés dans `main.c` (`set_callback_*`), `step()` appelé en continu par `cord_init.c`.

## Architecture (3 couches)

1. **Ce dépôt** — drivers bas niveau : `pinout.h` (toutes les broches), `gpio.h`, `multiplexer.h`/`mulpinout.h`, `timing.c`, `uart.c` (UART bit-bang), `motors.c` (PWM 20 kHz), `sound.c`, `leds.c`, `battery.c`, `charging.c`, `sensors.c`, `bumper.c`, `wheels.c` (quasi vide).
2. **`cordlib/`** (vendored — fork de `LibreRVAC/librervac-cordlib`, avec le fix `motor`/`move` pour XC32) — framework : protocole **CORD** (JSON sur UART, séparateur `0x1E`, auto-détection de débit), machine à callbacks, commandes `{"c":"motor"|"move"|"beep"}`, événements, rapports périodiques, modes `MODE_IDLE/WORKING/SLEEPING/DOCKING` (déclarés, pas encore utilisés).
3. **`jsmn/`** (vendored) — parser JSON embarqué.
4. **`pic32libs/`** (vendored) — legacy peripheral library Microchip pour le PIC32MX360F256L.

Esprit du projet : le PIC32 dialogue avec une **carte Linux/WiFi embarquée** via CORD (voir `PIN_LEGACY_LINUX_BOARD_*` dans `pinout.h`).

## État des lieux (audit initial)

### Fonctionnel
- Pinout complet, GPIO, multiplexeurs (IC16 + IC_SENSORS)
- Timing 1 ms (core timer)
- UART bit-bang : RX par interruption change-notice + auto-baud, TX par Timer4
- Moteurs : PWM 20 kHz via OC1/OC2/OC4 + Timer3, deadband 0.65, inversion de sens par broche PHASE
- Buzzer (OC5 + Timer2), LEDs + afficheur 7 segments (tickés dans l'ISR Timer1)
- Batterie : tension (avant/après shunt), courant, température thermistance, calibration
- Détection station de charge (`PIN_ADAPTER_DETECT`) + signal IR « charge me » 38 kHz généré quand docké (`sensors.c`)
- Bumper gauche/droit avec debounce 100 ms → événement CORD
- Protocole CORD fonctionnel (commandes motor/move/beep, événements)

### Manquant / TODO (≈50 TODO|FIXME|XXX hors submodules)
- Phase 2 faite : encodeurs quadrature (`wheels.c` → `cord_event_encoder`), odométrie (`odometry.c`, commande CORD `position`), capteurs chute/roue levée/IR dock lus dans `sensors_step()` avec arrêts sécurité, PI vitesse roues dans `cord_wheels_step()`
- Phase 3 faite : `navigation.c` (moves asservis odométrie 3.1, sécurité 3.2, couverture spirale+boustrophedon 3.3, homing IR dock 3.4, machine de modes 3.5), commandes CORD `clean`/`dock`/`stop`/`pause`
- **Pas de WiFi, pas de persistance inter-sessions** (phase 4b, bloquée par la phase 1) ; cartographie de **session** faite (phase 4a : `map.c`, commande CORD `map`)
- IMU : gyroscope **CruizCore R1050K** confirmé (0.5.6) — alim câblée (`imu.c`), driver UART à écrire (pins/baud à mesurer, `docs/audit-hardware.md`) ; `spi.c` existe mais inutilisé
- Bugs notés : reset `ticks = 0` toutes les 5 s dans `uart.c` (« SHITTY WORKAROUND »), `UpdateCoreTimer(FOSC/1000/2)` suspect dans `timing.c`, debounce dock perfectible

## Conventions de code

- C89/C90 + extensions GNU tolérées ; SDCC. Pas de C99 moderne (déclarations mixtes limitées).
- Fichiers par module : `truc.c` + `truc.h`, en-tête GPLv3 standard (copier le bloc d'un fichier existant).
- Macros GPIO : `CONFIGURE_PIN(PIN_X, INPUT|OUTPUT)`, `DIGPIN(PIN_X, on|off)`, `READPIN(PIN_X)`, `MULSEL`/`MULPIN` pour les multiplexeurs.
- `#pragma once` dans les headers. `#pragma config` uniquement dans `main.c`.
- Style : accolades K&R, 4 espaces, variables `snake_case`.
- **Ne pas ajouter de dépendances** sauf si le dépôt les utilise déjà (cordlib, jsmn, pic32libs uniquement).
- `cordlib/`, `jsmn/` et `pic32libs/` sont **vendored** (plus de submodules) : les modifier directement dans ce dépôt.

## Build et test

- **Build cible** : `make` → XC32 (`xc32-gcc`), produit `dist/firmware.hex/.elf/.map`.
- **Tests host** : `make test` — gcc + stubs PIC32 (`tests/stubs/xc.h`), 6 suites (motors, battery, charging, protocol, bumper, uart). **Jamais de flash sans `make test` vert.**
- **Lint** : `make lint` — cppcheck (warning, performance, portability).
- **Package** : `make package` — archive `dist/librervac-sr8730-firmware.tar.gz`.
- **CI** : `.github/workflows/ci.yml` — jobs `lint`, `test`, `build` (XC32 via `usimd/setup-xc-action`), `package`, sur push/PR.
- Le sandbox n'a **pas** XC32 installé : la compilation croisée se fait chez l'utilisateur ou en CI.

## Objectif du projet

Mener à complétion le firmware alternatif : base temps-réel solide (odométrie, asservissement, sécurité), **WiFi**, **cartographie permanente**, **navigation intelligente** (couverture + retour au dock).

**Priorité retenue par le porteur** : WiFi / application de contrôle d'abord, puis autonomie intelligente.

Voir `docs/plan.md` pour le plan de tâches détaillé et les pistes d'implémentation.

**Documents de référence :**
- `docs/audit.md` — **audit complet du projet** (architecture, qualité du code, bugs, budget hardware, pistes WiFi/stockage/navigation, orientation stratégique, réponses aux 5 questions)
- `docs/plan.md` — plan 6 phases (0 → 0.5 → 1 → 2 → 3 → 4 → 5) jusqu'à la complétion
- `docs/issues/` — **suivi par phase** (fichiers au format issue ; le tracker GitHub est indisponible en environnement agent, 403 sur l'API de mutation — convertir en issues réelles dès réactivation)

**Phases 0.5, 2, 3 et 4a faites** (navigation asservie, couverture, homing IR, modes, cartographie de session en RAM) + télécommande IR (`remote.c`) + **jumeau numérique `sim/`** (`make sim`, scénario E2E : allumage IR → clean → retour base → extinction IR ; host-only, jamais embarqué) + veille `power.c` (5.1) + mode diagnostic `diag.c` (commandes CORD `pins`/`mux`) + guide utilisateur `docs/user-guide.md` (5.4). Prochaine : Phase 1 (WiFi & contrôle à distance, priorité porteur) puis Phase 4b (cartographie permanente) — voir `docs/issues/` et `docs/plan.md`. Calibration odométrie : `docs/calibration.md` (constantes provisoires à mesurer sur le hardware).
