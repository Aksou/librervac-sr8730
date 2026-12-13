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

#include <stdint.h>

// Télécommande IR : les 7 récepteurs PIN_IR_SENSOR_* (mulpinout.h) sont
// multiplexés sur PIN_IC_SENSORS_X_IN. remote_step() balaie un récepteur
// par itération, débounce, puis dispatch l'action associée à la direction
// (mapping dans params.h, à calibrer avec la télécommande réelle).

typedef enum {
    REMOTE_DIR_RIGHT_RIGHT = 0,
    REMOTE_DIR_MIDDLE_RIGHT,
    REMOTE_DIR_FRONT_RIGHT,
    REMOTE_DIR_FRONT,
    REMOTE_DIR_FRONT_LEFT,
    REMOTE_DIR_MIDDLE_LEFT,
    REMOTE_DIR_LEFT_LEFT,
    REMOTE_DIR_COUNT
} remote_dir;

void remote_setup();
void remote_step();

// Dernière direction détectée (événement émis), -1 si aucune
int remote_last_dir();

// Index du récepteur en cours de balayage (hook pour le jumeau numérique sim/)
uint8_t remote_scan_index();
