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

// Jumeau numérique (phase 5.5) — scénario de bout en bout (make sim) :
//   allumage par signal IR télécommande -> clean (couverture + carte 4a)
//   -> retour à la base par IR télécommande -> extinction par IR télécommande.
// Le vrai firmware (main.c compilé avec -Dmain=firmware_main, cordlib, map.c,
// navigation.c, remote.c) tourne contre le monde virtuel de sim_world.c.

#include "tests/test_framework.h"

#include <string.h>
#include <math.h>
#include "xc.h"
#include "sim/sim.h"
#include "params.h"
#include "remote.h"
#include "map.h"
#include "odometry.h"
#include "cordlib/cord_hw.h"
#include "cordlib/cord_cordlib.h"
#include "cordlib/cord_wheels.h"
#include "cordlib/cord_protocol.h"
#include "cordlib/cord_connection.h"

int firmware_main(void); // main.c, compilé avec -Dmain=firmware_main
void step(void);

#define SIM_CLEAN_MS 30000u   // 30 s virtuelles de nettoyage (robot reste à portée IR de la base)
#define SIM_DOCK_TIMEOUT_MS 120000u // 120 s max pour le retour à la base

static char cord_log[262144];
static size_t cord_log_len;

static void drain_output(void) {
    while (cord_connection_output_size() > 0 && cord_log_len + 1 < sizeof(cord_log))
        cord_log[cord_log_len++] = (char) cord_connection_output_pull();
    cord_log[cord_log_len] = 0;
}

// Un pas de la boucle principale réelle (cf. cord_init.c) : le PI roues
// (cord_wheels_step) applique les consignes de vitesse aux moteurs, que le
// jumeau récupère via sim_cb_motor pour faire avancer la physique.
static void sim_step(void) {
    sim_tick();
    cord_protocol_process_input();
    cord_wheels_step();
    step();
    sim_time_ms++;
    drain_output();
}

// Injecte une pression sur la télécommande IR dans la direction `dir` :
// on pulse RB12 uniquement quand le balayage de remote.c sélectionne ce
// récepteur (3 lectures actives -> debounce validé).
static void press_remote(int dir) {
    int reads = 0;
    int guard = 0;
    int s;
    while (reads < 3 && guard < 200) {
        int sel = remote_scan_index() == (uint8_t) dir;
        PORTBbits.RB12 = sel ? 1 : 0;
        sim_step();
        if (sel)
            reads++;
        guard++;
    }
    PORTBbits.RB12 = 0;
    for (s = 0; s < REMOTE_DIR_COUNT; s++)
        sim_step();
}

static int count_cleaned_cells(void) {
    int cx, cy, n = 0;
    for (cy = 0; cy < MAP_GRID_H; cy++)
        for (cx = 0; cx < MAP_GRID_W; cx++)
            if (map_get_cell(cx, cy) == MAP_CELL_CLEANED)
                n++;
    return n;
}

static void run_tests(void) {
    long i;
    int cleaned;
    int docked = 0;
    float dist_dock;

    firmware_main();
    hw_setup();
    // le jumeau remplace le hardware : horloge virtuelle, batterie, moteurs
    set_callback_get_time_ms(&sim_cb_time_ms);
    set_callback_get_time(&sim_cb_time);
    set_callback_get_battery_status(&sim_cb_battery_status);
    set_callback_set_motor_throttle(&sim_cb_motor);
    sim_world_reset();
    drain_output();
    cord_mode = MODE_SLEEPING; // robot éteint/en veille avant le scénario

    // 1. allumage par signal IR de la télécommande
    press_remote(REMOTE_ACT_POWER);
    CHECK_EQ_INT(cord_mode, MODE_IDLE);
    CHECK(strstr(cord_log, "\"e\":\"remote\"") != NULL);

    // 2. démarrage du nettoyage par IR -> couverture + carte de session
    press_remote(REMOTE_ACT_CLEAN);
    CHECK_EQ_INT(cord_mode, MODE_WORKING);
    for (i = 0; i < SIM_CLEAN_MS; i++)
        sim_step();
    CHECK(odometry_get_x() != 0.0f || odometry_get_y() != 0.0f); // le robot a bougé
    cleaned = count_cleaned_cells();
    CHECK(cleaned > 20); // la carte 4a s'est peuplée pendant la session
    printf("sim: %d cellules nettoyées, pose=(%.2f, %.2f, %.2f)\n",
            cleaned, (double) sim_x, (double) sim_y, (double) sim_theta);

    // 3. retour à la base par IR -> homing -> événement "docked"
    press_remote(REMOTE_ACT_DOCK);
    for (i = 0; i < SIM_DOCK_TIMEOUT_MS && !docked; i++) {
        sim_step();
        if (strstr(cord_log, "\"e\":\"docked\"") != NULL)
            docked = 1;
    }
    CHECK(docked);
    CHECK(hw_is_docked());
    dist_dock = sqrtf((SIM_DOCK_X - sim_x) * (SIM_DOCK_X - sim_x)
                    + (SIM_DOCK_Y - sim_y) * (SIM_DOCK_Y - sim_y));
    CHECK(dist_dock < 0.3f);

    // 4. extinction par signal IR de la télécommande -> veille (5.1)
    press_remote(REMOTE_ACT_POWER);
    CHECK_EQ_INT(cord_mode, MODE_SLEEPING);
    CHECK(strstr(cord_log, "\"e\":\"sleep\"") != NULL);
}

TEST_MAIN()
