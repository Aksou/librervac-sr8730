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

// Host unit tests for map.c (phase 4a: cartographie de session).
// Compiled with a small grid (-DMAP_GRID_W=16 -DMAP_GRID_H=16, see Makefile)
// so that the whole map_report() stream fits in the host CORD output ring.

#include "test_framework.h"

#include <string.h>
#include <math.h>
#include "xc.h"
#include "../map.h"
#include "../params.h"
#include "../odometry.h"
#include "../cordlib/cord_wheels.h"
#include "../cordlib/cord_motors.h"
#include "../cordlib/cord_cordlib.h"
#include "../cordlib/cord_hw.h"
#include "../cordlib/cord_connection.h"
#include "../cordlib/cord_protocol.h"

#define REV_METERS (2.0 * M_PI * WHEEL_RADIUS) // distance per 24 ticks
#define TICKS_PER_METER (WHEEL_ENCODER_TICKS_PER_REV / REV_METERS)

static uint_fast32_t sim_time_ms;
static int map_cb_count;

static uint_fast32_t cb_get_time_ms(void) {
    return sim_time_ms;
}

static void cb_toggle_interrupts(bool enable) {
    (void) enable;
}

static void cb_report_map(void) {
    map_cb_count++;
}

static void reset_all(void) {
    sim_time_ms = 1000;
    map_cb_count = 0;
    cord_wheels_reset_ticks();
    odometry_reset();
    map_reset();
    cord_mode = MODE_IDLE;
    while (cord_connection_output_size() > 0)
        cord_connection_output_pull();
}

// Feed both encoders with the ticks corresponding to `meters` forward
static void drive_forward(float meters) {
    int ticks = (int)(meters * TICKS_PER_METER);
    cord_event_encoder(WHEEL_LEFT, ticks);
    cord_event_encoder(WHEEL_RIGHT, ticks);
    odometry_step();
}

// Rotate in place by `angle` rad (positive = left)
static void turn(float angle) {
    int ticks = (int)(fabsf(angle) * WHEEL_GAP / 2.0f * TICKS_PER_METER);
    if (angle > 0) {
        cord_event_encoder(WHEEL_LEFT, -ticks);
        cord_event_encoder(WHEEL_RIGHT, ticks);
    } else {
        cord_event_encoder(WHEEL_LEFT, ticks);
        cord_event_encoder(WHEEL_RIGHT, -ticks);
    }
    odometry_step();
}

static size_t drain_output(char *out, size_t cap) {
    size_t n = 0;
    while (cord_connection_output_size() > 0 && n + 1 < cap)
        out[n++] = (char) cord_connection_output_pull();
    out[n] = 0;
    return n;
}

static int count_occurrences(const char *haystack, const char *needle) {
    int count = 0;
    const char *p = haystack;
    size_t len = strlen(needle);
    while ((p = strstr(p, needle)) != NULL) {
        count++;
        p += len;
    }
    return count;
}

static void run_tests(void) {
    char out[4096];
    int expected_chunks;

    set_callback_get_time_ms(&cb_get_time_ms);
    set_callback_toggle_interrupts(&cb_toggle_interrupts);
    set_callback_report_map(&cb_report_map);
    cord_wheels_set_ticks_per_meter(TICKS_PER_METER);

    // map_step marks the current cell CLEANED only in MODE_WORKING
    reset_all();
    cord_mode = MODE_WORKING;
    map_step();
    CHECK_EQ_INT(map_get_cell_world(0, 0), MAP_CELL_CLEANED);

    reset_all();
    cord_mode = MODE_IDLE;
    map_step();
    CHECK_EQ_INT(map_get_cell_world(0, 0), MAP_CELL_UNKNOWN);

    // out-of-bounds cells read as UNKNOWN, marking them is a no-op
    reset_all();
    CHECK_EQ_INT(map_get_cell(-1, 0), MAP_CELL_UNKNOWN);
    CHECK_EQ_INT(map_get_cell(MAP_GRID_W, MAP_GRID_H), MAP_CELL_UNKNOWN);
    map_mark_obstacle_world(1000.0f, 1000.0f);
    CHECK_EQ_INT(map_get_cell(MAP_GRID_W - 1, MAP_GRID_H - 1), MAP_CELL_UNKNOWN);

    // driving forward while WORKING marks the cells along the line
    reset_all();
    cord_mode = MODE_WORKING;
    map_step();
    {
        int i;
        for (i = 0; i < 5; i++) { // ~0.63 m in 5 steps
            drive_forward(0.126f);
            map_step();
        }
    }
    CHECK_EQ_INT(map_get_cell_world(0, 0), MAP_CELL_CLEANED);
    CHECK_EQ_INT(map_get_cell_world(0.5f, 0), MAP_CELL_CLEANED);
    CHECK_EQ_INT(map_get_cell_world(0.3f, 0.3f), MAP_CELL_UNKNOWN); // off the line
    CHECK_EQ_INT(map_get_cell_world(0, 1.5f), MAP_CELL_UNKNOWN);

    // map_step must not overwrite an OBSTACLE cell
    map_mark_obstacle_world(0.2f, 0);
    CHECK_EQ_INT(map_get_cell_world(0.2f, 0), MAP_CELL_OBSTACLE);
    drive_forward(0.2f - odometry_get_x()); // back onto the obstacle cell
    map_step();
    CHECK_EQ_INT(map_get_cell_world(odometry_get_x(), odometry_get_y()), MAP_CELL_OBSTACLE);

    // 4a.4 map_dist_to_cleaned: nothing cleaned ahead -> max_dist
    reset_all();
    cord_mode = MODE_WORKING;
    map_step();
    CHECK_NEAR(map_dist_to_cleaned(2.0f), 2.0, 0.001);
    // décalage en y (~0.35 m) pour ne pas rouler exactement sur une
    // frontière de cellule (y=0), cas dégénéré pour la sonde
    turn((float)M_PI / 2);
    drive_forward(0.35f);
    turn(-(float)M_PI / 2);
    {
        int i;
        for (i = 0; i < 5; i++) {
            drive_forward(0.126f);
            map_step();
        }
    }
    // ahead of the current pose (~0.63 m) nothing is cleaned yet
    CHECK_NEAR(map_dist_to_cleaned(2.0f), 2.0, 0.001);
    // after a half-turn, the cleaned line lies ahead: stop at once
    turn((float)M_PI);
    CHECK_NEAR(map_dist_to_cleaned(2.0f), 0.0, 0.001);

    // map_report: map-begin + N map-chunk + map-end, in order
    reset_all();
    cord_mode = MODE_WORKING;
    map_step();
    drive_forward(0.3f);
    map_step();
    expected_chunks = (MAP_GRID_BYTES + MAP_CHUNK_BYTES - 1) / MAP_CHUNK_BYTES;
    map_report();
    CHECK(drain_output(out, sizeof(out)) > 0);
    {
        const char *begin = strstr(out, "\"e\":\"map-begin\"");
        const char *chunk = strstr(out, "\"e\":\"map-chunk\"");
        const char *end = strstr(out, "\"e\":\"map-end\"");
        CHECK(begin != NULL);
        CHECK(chunk != NULL);
        CHECK(end != NULL);
        CHECK(begin < chunk && chunk < end);
        CHECK_EQ_INT(count_occurrences(out, "\"e\":\"map-chunk\""), expected_chunks);
        CHECK(strstr(out, "\"w\":") != NULL);
        CHECK(strstr(out, "\"h\":") != NULL);
    }

    // CORD command {"c":"map"} triggers the registered report callback
    reset_all();
    {
        const char *cmd = "{\"c\":\"map\"}";
        size_t i;
        for (i = 0; cmd[i] != 0; i++) {
            cord_connection_input_put((uint_fast8_t) cmd[i]);
            cord_protocol_process_input();
        }
        cord_connection_input_put(SEP);
        cord_protocol_process_input();
        CHECK_EQ_INT(map_cb_count, 1);
    }
}

TEST_MAIN()
