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

## 📋 Checklist 4a — Cartographie de session

- [ ] **4a.1 — Modèle de carte**
  - Grille d'occupation en RAM (10 cm/cellule, 2 bits/cellule)
  - Taille max dans `params.h` + `_Static_assert` budget RAM (32 Ko)
- [ ] **4a.2 — Fusion carte + odométrie**
  - Mise à jour des cellules visitées pendant le nettoyage (depuis `odometry.c`)
  - Recalage simple (pas de SLAM complet sur 32 Ko RAM)
- [ ] **4a.3 — Sérialisation carte**
  - Format compact binaire sur CORD (événements `map-chunk`) — UART existant, sans WiFi
  - Reconstruction côté appli
- [ ] **4a.4 — Couverture intelligente intra-session**
  - Le robot ne repasse pas sur les cellules déjà nettoyées de la session en cours

## ⏸ Checklist 4b — Cartographie permanente (reportée, bloquée par la Phase 1)

- [ ] **4b.1 — Stockage (décision retenue : hybride)**
  - Writer/lecteur NVM flash interne (settings/calibration), zone réservée en fin de flash, wear-leveling simple
  - Carte complète sur co-processeur (piste A) ou EEPROM I2C/SPI externe (piste B)
- [ ] **4b.2 — Persistance inter-sessions**
  - Sauvegarde auto en fin de nettoyage / batterie faible
  - Restauration au boot

## ✅ Critères d'acceptation

### 4a
- [ ] La carte de la session est visualisable via CORD (`map-chunk`) pendant le nettoyage
- [ ] Les cellules visitées sont marquées au fil de l'odométrie
- [ ] Le robot évite les zones déjà nettoyées de la session en cours
- [ ] `make test` vert + CI 4 jobs verts

### 4b (à re-vérifier quand la Phase 1 sera faite)
- [ ] La carte persiste après extinction du robot
- [ ] La carte est visualisable dans l'appli de contrôle (Phase 1.4)

## 🔗 Références

- `docs/audit.md` §8 (stockage), §6 (budget hardware)
- `docs/plan.md` Phases 4a / 4b

## 🗒 Notes

- Ne **jamais** stocker la carte complète en flash interne du PIC32 — 256 Ko ne tiennent pas firmware + carte
- Le SLAM complet (lidar/caméra) est **hors scope PIC32** — réservé au co-processeur si ambitieux
