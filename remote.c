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

// Télécommande IR (objectif du scénario E2E du jumeau numérique, phase 5.5) :
// allumage/extinction par signal IR (power), démarrage du nettoyage (clean),
// retour à la base (dock). La direction détectée (quel récepteur voit la
// télécommande) est rapportée sur CORD : {"e":"remote","dir":N}.

#include "remote.h"
#include "params.h"
#include "pinout.h"
#include "multiplexer.h"
#include "cordlib/cord_hw.h"
#include "cordlib/cord_cordlib.h"
#include "cordlib/cord_protocol.h"
#include <stdbool.h>
#include <stdint.h>

// Un récepteur par itération : le multiplexeur a besoin d'un temps de
// stabilisation entre deux sélections.
#define REMOTE_DEBOUNCE_READS 3 // lectures consécutives actives avant validation

// L'ordre suit mulpinout.h (PIN_IR_SENSOR_* = IC_SENSORS, 0..6)
static const uint8_t sensor_pin[REMOTE_DIR_COUNT] = { 0, 1, 2, 3, 4, 5, 6 };

static uint8_t active_count[REMOTE_DIR_COUNT];
static uint8_t scan_idx;
static int last_dir;

void remote_setup() {
    int i;
    for (i = 0; i < REMOTE_DIR_COUNT; i++)
        active_count[i] = 0;
    scan_idx = 0;
    last_dir = -1;
    MULSEL(PIN_IR_SENSOR_FRONT);
}

static void remote_dispatch(int dir) {
    cord_write_packet(40, JSON({"e":"remote","dir":%d}), (int) dir);
    if ((int) dir == REMOTE_ACT_CLEAN) {
        hw_start_clean();          // bouton clean -> nettoyage (3.3)
    } else if ((int) dir == REMOTE_ACT_DOCK) {
        hw_start_dock();           // bouton retour base -> homing (3.4)
    } else if ((int) dir == REMOTE_ACT_POWER) {
        if (cord_mode == MODE_SLEEPING)
            cord_set_mode(MODE_IDLE);   // réveil par la télécommande
        else {
            hw_stop_all();
            cord_set_mode(MODE_SLEEPING); // extinction par la télécommande (5.1)
        }
    }
}

void remote_step() {
    bool active;
    I_MULSEL(IC_SENSORS, sensor_pin[scan_idx]); // sélection dynamique du récepteur
    active = READPIN(PIN_IC_SENSORS_X_IN);
    if (active) {
        if (++active_count[scan_idx] == REMOTE_DEBOUNCE_READS) {
            last_dir = (int) scan_idx;
            remote_dispatch(last_dir);
        }
    } else {
        active_count[scan_idx] = 0;
    }
    scan_idx = (uint8_t)((scan_idx + 1) % REMOTE_DIR_COUNT);
}

int remote_last_dir() {
    return last_dir;
}

uint8_t remote_scan_index() {
    return scan_idx;
}
