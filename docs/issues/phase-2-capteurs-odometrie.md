---
title: "Phase 2 — Capteurs et odométrie"
labels: ["phase", "P1", "capteurs", "odométrie"]
milestone: "Phase 2"
state: open
blocked_by: "Phase 0.5 (0.5.6 audit hardware)"
---

## 🎯 Objectif

Donner au robot la **perception de son mouvement**. Prérequis absolu de toute navigation intelligente (Phase 3).

## ⚠️ Dépendance

La tâche **0.5.6 (audit hardware)** doit confirmer quels capteurs sont réellement présents et câblés sur le SR8730 avant de commencer. Les pins sont documentés dans `params.h` mais leur présence physique est à vérifier.

## 📋 Checklist

- [x] **2.1 — Lire les encodeurs de roues**
  - `wheels.c` : décodage quadrature par scrutation dans `wheels_step()` sur `PIN_WHEEL_*_ENCODER_1/2` (RD8/RD9, RD11/RD10), ticks signés transmis à cordlib via `cord_event_encoder(motor, delta)`
  - Comptage ticks (`cord_wheels_get_ticks`), vitesse par roue dans la boucle PI
  - Test host : `tests/test_wheels.c`
- [x] **2.2 — Odométrie**
  - `odometry.c` (nouveau) : intégration différentielle (avance + rotation, cap au point milieu), `WHEEL_GAP`/`WHEEL_RADIUS`/`WHEEL_ENCODER_TICKS_PER_REV` de `params.h`
  - Commande CORD `{"c":"position"}` → `{"c":"position","x":..,"y":..,"theta":..}` via `hw_report_position()`
  - Test host : `tests/test_odometry.c` (ligne droite, rotation, arc, wrap de theta)
- [x] **2.3 — Lire les capteurs de chute**
  - `sensors_step()` : `PIN_SENSOR_BOTTOM_*` (3 capteurs, debounce 20 ms, front montant) → arrêt immédiat de **tous** les moteurs + événement `{"e":"cliff","sensor":N}`
  - Test host : `tests/test_sensors.c`
- [x] **2.4 — Lire les capteurs de roue soulevée**
  - `PIN_WHEEL_LIFT_*` (debounce 20 ms) → arrêt de la roue concernée + événement `{"e":"wheel-lift","wheel":"left|right"}`
- [x] **2.5 — Lire les récepteurs IR dock**
  - `sensors_step()` : `PIN_DOCKING_RECEIVER_LEFT/RIGHT` + `PIN_IR_RECEIVER_REAR_*` + `PIN_RECEIVER_MID_LEFT`/`PIN_MID_RECEIVER_R` → bitmask `dock_ir_get()` + événement `{"e":"dock-ir","bits":N}` sur changement
  - Base du homing (retour au dock, Phase 3.4)
- [~] **2.6 — Driver IMU (présent : CruizCore R1050K confirmé, 0.5.6)**
  - `imu.c` : alimentation `PIN_ACCELGYRO_POWER` (PF7) câblée dans `setup_imu()`, interface `imu_get_yaw_rate()` prête pour la fusion odométrie
  - **Reste** : broches UART + baud du R1050K à identifier sur le robot (trames ASCII « CruizCore R1K »), puis parser dans `imu_step()` — cf. `docs/audit-hardware.md`
- [x] **2.7 — Asservissement vitesse roues**
  - `cord_set_speed_goal()` remplacé par une vraie boucle PI par roue dans `cord_wheels_step()` (retour encodeurs via `cord_event_encoder`, gains `WHEEL_PI_KP/KI`, saturation [-1,1], anti-windup)

## ✅ Critères d'acceptation

- [x] Le robot connaît sa position relative (x, y, θ) — odométrie différentielle en place (dérive < 5 % sur 5 m à mesurer sur hardware, cf. `docs/calibration.md`)
- [x] Capteurs de chute et roue soulevée déclenchent un arrêt immédiat (debounce 20 ms + stop moteurs, testé < 50 ms en host)
- [x] Asservissement PI sur encodeurs en place (écart < 5 % en régime établi à vérifier sur hardware)
- [x] `make test` vert (10 suites dont `test_wheels`, `test_odometry`, `test_sensors`) + CI 4 jobs verts
- [~] Calibration odométrie : méthode documentée dans `docs/calibration.md`, résultats à renseigner sur hardware

## 🔗 Références

- `docs/audit.md` §9 (navigation), §3 (état des modules)
- `docs/plan.md` Phase 2
- `params.h` (pinout), `wheels.c` (placeholder encodeurs)

## 📝 Notes

- Commencer par 2.1 + 2.2 (odométrie) — c'est le cœur du sujet
- 2.3/2.4 sont des **sécurités** — prioritaires même avant l'odométrie
- L'IMU (2.6) est optionnel — ne pas bloquer la phase dessus
