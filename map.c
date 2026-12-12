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

// Phase 4a — cartographie de session. Grille d'occupation en RAM (2 bits par
// cellule), mise à jour depuis l'odométrie pendant le nettoyage (4a.2) et
// sérialisée sur CORD en chunks hex (4a.3). La persistance inter-sessions
// est reportée à la phase 4b (stockage externe, bloquée par la phase 1).

#include "map.h"
#include "params.h"
#include "odometry.h"
#include "cordlib/cord_cordlib.h"
#include "cordlib/cord_protocol.h"
#include <stdint.h>
#include <string.h>
#include <math.h>

_Static_assert(MAP_GRID_BYTES <= MAP_RAM_BUDGET,
        "la grille de la carte depasse le budget RAM (32 Ko au total)");
_Static_assert(MAP_GRID_W > 0 && MAP_GRID_H > 0, "dimensions de grille invalides");

static uint8_t grid[MAP_GRID_BYTES];
static float origin_x, origin_y, origin_theta;

static map_cell_state cell_get(int cx, int cy) {
    int idx;
    int shift;
    if (cx < 0 || cy < 0 || cx >= MAP_GRID_W || cy >= MAP_GRID_H)
        return MAP_CELL_UNKNOWN;
    idx = cy * MAP_GRID_W + cx;
    shift = (idx & 3) * 2;
    return (map_cell_state)((grid[idx >> 2] >> shift) & 0x3);
}

static void cell_set(int cx, int cy, map_cell_state state) {
    int idx;
    unsigned shift;
    if (cx < 0 || cy < 0 || cx >= MAP_GRID_W || cy >= MAP_GRID_H)
        return;
    idx = cy * MAP_GRID_W + cx;
    shift = (unsigned)((idx & 3) * 2);
    grid[idx >> 2] = (uint8_t)((grid[idx >> 2] & ~(0x3u << shift))
                               | ((unsigned)state << shift));
}

// Repère local de la carte : origine = pose au map_reset(), axes tournés de
// -origin_theta pour que le robot parte en ligne droite suivant +x local.
static void world_to_cell(float x, float y, int *cx, int *cy) {
    float dx = x - origin_x;
    float dy = y - origin_y;
    float lx = dx * cosf(origin_theta) + dy * sinf(origin_theta);
    float ly = -dx * sinf(origin_theta) + dy * cosf(origin_theta);
    *cx = (int)floorf(lx / MAP_CELL_SIZE) + MAP_GRID_W / 2;
    *cy = (int)floorf(ly / MAP_CELL_SIZE) + MAP_GRID_H / 2;
}

void map_reset(void) {
    memset(grid, 0, sizeof(grid));
    origin_x = odometry_get_x();
    origin_y = odometry_get_y();
    origin_theta = odometry_get_theta();
}

void map_step(void) {
    int cx, cy;
    if (cord_mode != MODE_WORKING)
        return;
    world_to_cell(odometry_get_x(), odometry_get_y(), &cx, &cy);
    if (cell_get(cx, cy) == MAP_CELL_UNKNOWN)
        cell_set(cx, cy, MAP_CELL_CLEANED);
}

map_cell_state map_get_cell(int cx, int cy) {
    return cell_get(cx, cy);
}

map_cell_state map_get_cell_world(float x, float y) {
    int cx, cy;
    world_to_cell(x, y, &cx, &cy);
    return cell_get(cx, cy);
}

void map_mark_obstacle_world(float x, float y) {
    int cx, cy;
    world_to_cell(x, y, &cx, &cy);
    cell_set(cx, cy, MAP_CELL_OBSTACLE);
}

float map_dist_to_cleaned(float max_dist) {
    float th = odometry_get_theta();
    float x = odometry_get_x();
    float y = odometry_get_y();
    int steps = (int)(max_dist / MAP_CELL_SIZE);
    int i;
    for (i = 1; i <= steps; i++) {
        float d = (float)i * MAP_CELL_SIZE;
        float r;
        int cx, cy;
        world_to_cell(x + d * cosf(th), y + d * sinf(th), &cx, &cy);
        if (cell_get(cx, cy) == MAP_CELL_CLEANED) {
            r = d - MAP_CELL_SIZE;
            return r > 0 ? r : 0;
        }
    }
    return max_dist;
}

static const char HEX_DIGITS[] = "0123456789abcdef";

void map_report(void) {
    int total = (MAP_GRID_BYTES + MAP_CHUNK_BYTES - 1) / MAP_CHUNK_BYTES;
    int i;
    cord_write_packet(80, JSON({"e":"map-begin","w":%d,"h":%d,"cell":%f,"n":%d}),
            MAP_GRID_W, MAP_GRID_H, (double) MAP_CELL_SIZE, total);
    for (i = 0; i < total; i++) {
        char hex[MAP_CHUNK_BYTES * 2 + 1];
        int off = i * MAP_CHUNK_BYTES;
        int len = MAP_GRID_BYTES - off;
        int j;
        if (len > MAP_CHUNK_BYTES)
            len = MAP_CHUNK_BYTES;
        for (j = 0; j < len; j++) {
            hex[2 * j]     = HEX_DIGITS[grid[off + j] >> 4];
            hex[2 * j + 1] = HEX_DIGITS[grid[off + j] & 0x0F];
        }
        hex[2 * len] = 0;
        cord_write_packet(200, JSON({"e":"map-chunk","i":%d,"d":"%s"}), i, hex);
    }
    cord_write_packet(40, JSON({"e":"map-end"}));
}
