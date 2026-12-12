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

#include <stdbool.h>

// Phase 4a — cartographie de session (RAM uniquement, aucune persistance).
// Grille d'occupation 2 bits/cellule, ancrée sur la pose odométrique au
// dernier map_reset() (appelé au démarrage de chaque nettoyage).

#define MAP_GRID_CELLS (MAP_GRID_W * MAP_GRID_H)
#define MAP_GRID_BYTES ((MAP_GRID_CELLS * 2 + 7) / 8) // 2 bits par cellule
#define MAP_CHUNK_BYTES 48 // 96 caractères hex + overhead < PROTOCOL_BUFFER_SIZE

typedef enum {
    MAP_CELL_UNKNOWN = 0,
    MAP_CELL_CLEANED = 1,  // cellule traversée pendant le nettoyage
    MAP_CELL_OBSTACLE = 2  // cellule où un choc bumper a été subi
} map_cell_state;

void map_reset(void); // vide la grille, ancre l'origine sur la pose odométrique
void map_step(void);  // marque la cellule courante CLEANED si MODE_WORKING

map_cell_state map_get_cell(int cx, int cy); // MAP_CELL_UNKNOWN si hors grille
map_cell_state map_get_cell_world(float x, float y);
void map_mark_obstacle_world(float x, float y);

// 4a.4 : distance (m) jusqu'à la prochaine cellule CLEANED dans le cap
// courant (pose odométrique), bornée à max_dist.
float map_dist_to_cleaned(float max_dist);

// Sérialisation CORD (commande "map") : map-begin + map-chunk (hex) + map-end
void map_report(void);
