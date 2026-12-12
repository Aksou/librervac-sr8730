/*
 * This file is part of the LibreRVAC project
 *
 * Copyright © 2015-2016
 *     Aleks-Daniel Jakimenko-Aleksejev <alex.jakimenko@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#define WHEEL_GAP 0.3 // TODO calibrer (docs/calibration.md)
#define WHEEL_RADIUS 0.06 // TODO calibrer (docs/calibration.md)
// Quadrature ticks per wheel revolution — à mesurer sur le hardware
// (docs/calibration.md). Valeur bidon tant que non mesurée.
#define WHEEL_ENCODER_TICKS_PER_REV 24 // TODO

// --- Phase 3 : navigation intelligente ---
#define NAV_VMAX 0.25f        // consigne vitesse max (m/s)
#define NAV_WMAX 1.5f         // consigne rotation max (rad/s)
#define NAV_KP_LIN 1.2f       // gain P distance
#define NAV_KP_ANG 2.5f       // gain P cap
#define NAV_EPS_DIST 0.02f    // tolerance fin de move (m)
#define NAV_EPS_ANG 0.03f     // tolerance fin de rotation (rad)
#define NAV_COVER_SPIRAL_STEPS 8  // nombre de cotes de la spirale initiale
#define NAV_COVER_SPIRAL_STEP 0.25f // m, increment de cote de la spirale
#define NAV_COVER_SPIRAL_FIRST 0.3f // m, longueur du premier segment
#define NAV_COVER_LINE 1.0f   // m, longueur des lignes boustrophedon
#define NAV_RECOVER_BACK 0.15f // m, recul apres un choc en mode WORKING
#define NAV_BATTERY_LOW 0.2f  // fraction -> declenchement homing (3.4)
#define NAV_DOCK_TIMEOUT_MS 30000 // abandon du homing apres 30 s
#define NAV_DOCK_SEARCH_W 0.6f   // rad/s, rotation de recherche du dock
#define NAV_DOCK_SPEED 0.12f     // m/s, vitesse d'approche du dock

// --- Phase 4a : cartographie de session (RAM uniquement) ---
#define MAP_CELL_SIZE 0.10f  // m par cellule
#ifndef MAP_GRID_W         // surchargeable en test host (petite grille)
#define MAP_GRID_W 100       // cellules sur x -> 10 m
#endif
#ifndef MAP_GRID_H
#define MAP_GRID_H 100       // cellules sur y -> 10 m
#endif
#define MAP_RAM_BUDGET 4096  // octets max pour la grille (sur 32 Ko de RAM)

// --- Télécommande IR (remote.c) : direction du récepteur -> action ---
// Valeurs provisoires, à calibrer avec la télécommande réelle
// (docs/calibration.md). Indices = PIN_IR_SENSOR_* (mulpinout.h).
#define REMOTE_ACT_CLEAN 3 // PIN_IR_SENSOR_FRONT       -> start clean
#define REMOTE_ACT_DOCK  6 // PIN_IR_SENSOR_LEFT_LEFT   -> retour base
#define REMOTE_ACT_POWER 0 // PIN_IR_SENSOR_RIGHT_RIGHT -> power on/off
