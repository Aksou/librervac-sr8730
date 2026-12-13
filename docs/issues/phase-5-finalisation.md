---
title: "Phase 5 — Finalisation"
labels: ["phase", "P3", "finalisation", "polish"]
milestone: "Phase 5"
state: open
blocked_by: "Phases 1-4"
---

## 🎯 Objectif

Livrer un firmware **fini, documenté et agréable à utiliser** : basse consommation, calibration guidée, télémétrie complète, documentation utilisateur.

## 📋 Checklist

- [ ] **5.1 — Mode basse consommation**
  - `MODE_SLEEPING` : périphériques arrêtés, réveil sur bouton/événement
  - Consommation en veille < 1 mA (à mesurer)
- [ ] **5.2 — Calibration assistée**
  - Procédure guidée (encodeurs, batterie, boussole) via CORD
  - Stockage en NVM (voir Phase 4.2)
- [ ] **5.3 — Télémétrie complète**
  - Batterie, capteurs, position, carte — flux périodique vers l'appli
- [ ] **5.4 — Documentation utilisateur**
  - Flash, appli, protocole CORD pour développeurs
  - Guide de dépannage
- [ ] **5.5 — CI durcie & banc de test**
  - ✅ **Jumeau numérique livré** : `sim/` host-only — monde virtuel (pièce 5×4 m, base IR, robot différentiel : encodeurs quadrature, bumper, IR dock, détecteur de base) + horloge virtuelle, linkant le **vrai firmware** (`main.c` via `-Dmain=firmware_main -DTESTING`, cordlib, `map.c`, `navigation.c`, `remote.c`). Cible `make sim` + job CI `sim`.
  - ✅ Scénario E2E vert : allumage IR télécommande → clean (carte 4a peuplée) → retour base IR (`docked`) → extinction IR (`MODE_SLEEPING`) — 9 checks dans `sim/sim_main.c`.
  - **Scénario de bout en bout visé** : allumage par **signal IR de la télécommande** → démarrage du nettoyage → couverture complète (carte 4a peuplée) → **retour à la base** (homing IR dock) à la fin du travail → **extinction par signal IR de la télécommande**.
  - ✅ Module `remote.c` livré (branche `vibe/remote-ir-f9afd5`) : balayage round-robin des 7 `PIN_IR_SENSOR_*` via `PIN_IC_SENSORS_X_IN`, debounce 3 lectures, événement CORD `{"e":"remote","dir":N}` + actions (mapping provisoire dans `params.h`, à calibrer : front=clean, left-left=dock, right-right=power on/off). Tests : `test_remote.c` (21 checks).
  - Job `test-flash` (smoke test sur hardware via banc de test réel, en complément du jumeau)
  - Badge de couverture dans le README

## ✅ Critères d'acceptation

- [ ] Autonomie batterie documentée (temps de nettoyage réel)
- [ ] Procédure de calibration réalisable par un utilisateur non-développeur
- [ ] Documentation à jour (README + `docs/`)
- [ ] CI 4 jobs verts + job `sim` vert (scénario clean complet dans le jumeau numérique) + smoke test hardware
- [ ] Release v1.0 taguée

## 🔗 Références

- `docs/plan.md` Phase 5
- `docs/audit.md` §10

## 📝 Notes

- Dernière phase avant la **release v1.0**
- La télémétrie (5.3) dépend de la Phase 1 (WiFi) et de la Phase 4 (carte)
- Le jumeau numérique (5.5) permet de valider navigation/cartographie/homing en CI **sans banc hardware** ; les fichiers `sim/` vivent hors de la racine pour ne jamais être compilés dans le firmware (`SRCS_TARGET` = `*.c` racine)
