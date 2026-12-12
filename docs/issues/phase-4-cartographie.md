---
title: "Phase 4a — Cartographie de session"
labels: ["phase", "P2", "mapping", "session"]
milestone: "Phase 4"
state: open
blocked_by: "Phase 2 (odométrie) ✅, Phase 3 (navigation) ✅"
---

## 🎯 Objectif

Cartographier la **session en cours** : le robot construit une grille d'occupation en RAM pendant le nettoyage et la streame sur CORD. Aucune persistance entre les sessions — voir **Phase 4b** ci-dessous.

## 🗺 Stratégie retenue — découpe 4a/4b

| Phase | Données | Stockage | Dépend de |
|---|---|---|---|
| **4a — session** | Carte de la session en cours | **RAM du PIC32** (10 cm/cellule, 2 bits/cellule, ~2,5 Ko pour 10 m × 10 m) | Phases 2 + 3 ✅ |
| **4b — permanente** | Carte complète inter-sessions, settings/calibration | **Co-processeur** (piste A : SD/RAM) ou **EEPROM I2C/SPI 24LC256** (piste B) ; settings en flash NVM interne | **Phase 1 (co-processeur)** |

## 📋 Checklist 4a — Cartographie de session ✅

- [x] **4a.1 — Modèle de carte**
  - `map.c` : grille d'occupation en RAM (10 cm/cellule, 2 bits/cellule), `MAP_GRID_W/H` dans `params.h`
  - `_Static_assert` budget RAM (`MAP_RAM_BUDGET` = 4 Ko sur 32 Ko)
- [x] **4a.2 — Fusion carte + odométrie**
  - `map_step()` marque la cellule courante `CLEANED` si `MODE_WORKING` (depuis `odometry.c`), origine = pose au `map_reset()`
  - Choc bumper en WORKING → cellule `OBSTACLE` (`map_mark_obstacle_world`)
- [x] **4a.3 — Sérialisation carte**
  - Commande CORD `map` → `map_report()` : `map-begin` + `map-chunk` (hex) + `map-end` — UART existant, sans WiFi
- [x] **4a.4 — Couverture intelligente intra-session**
  - `cover_advance()` raccourcit les segments via `map_dist_to_cleaned()` : pas de re-passage sur les cellules nettoyées de la session

## ⏸ Checklist 4b — Cartographie permanente (reportée, bloquée par la Phase 1)

- [ ] **4b.1 — Stockage (décision retenue : hybride)**
  - Writer/lecteur NVM flash interne (settings/calibration), zone réservée en fin de flash, wear-leveling simple
  - Carte complète sur co-processeur (piste A) ou EEPROM I2C/SPI externe (piste B)
- [ ] **4b.2 — Persistance inter-sessions**
  - Sauvegarde auto en fin de nettoyage / batterie faible
  - Restauration au boot

## ✅ Critères d'acceptation

### 4a
- [x] La carte de la session est visualisable via CORD (`map-chunk`) pendant le nettoyage
- [x] Les cellules visitées sont marquées au fil de l'odométrie
- [x] Le robot évite les zones déjà nettoyées de la session en cours
- [x] `make test` vert (12 suites dont `test_map`, 23 checks) + CI 4 jobs verts

### 4b (à re-vérifier quand la Phase 1 sera faite)
- [ ] La carte persiste après extinction du robot
- [ ] La carte est visualisable dans l'appli de contrôle (Phase 1.4)

## 🔗 Références

- `docs/audit.md` §8 (stockage), §6 (budget hardware)
- `docs/plan.md` Phases 4a / 4b

## 🗒 Notes

- Ne **jamais** stocker la carte complète en flash interne du PIC32 — 256 Ko ne tiennent pas firmware + carte
- Le SLAM complet (lidar/caméra) est **hors scope PIC32** — réservé au co-processeur si ambitieux
