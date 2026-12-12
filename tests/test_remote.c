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

// Host unit tests for remote.c (télécommande IR, scénario E2E phase 5.5).
// The multiplexed input PIN_IC_SENSORS_X_IN is RB12 in the stubs (active
// HIGH per pinout.h). A "button press" on direction `dir` is simulated by
// pulsing RB12 only while the round-robin scan selects that sensor.

#include "test_framework.h"

#include <string.h>
#include "xc.h"
#include "../remote.h"
#include "../params.h"
#include "../cordlib/cord_hw.h"
#include "../cordlib/cord_cordlib.h"
#include "../cordlib/cord_connection.h"

static uint_fast32_t sim_time_ms;
static int clean_count, dock_count, stop_count;

static uint_fast32_t cb_get_time_ms(void) {
    return sim_time_ms;
}

static void cb_toggle_interrupts(bool enable) {
    (void) enable;
}

static void cb_start_clean(void) { clean_count++; }
static void cb_start_dock(void) { dock_count++; }
static void cb_stop_all(void) { stop_count++; }

static void reset_all(void) {
    sim_time_ms = 1000;
    clean_count = dock_count = stop_count = 0;
    cord_mode = MODE_IDLE;
    PORTBbits.RB12 = 0;
    remote_setup();
    while (cord_connection_output_size() > 0)
        cord_connection_output_pull();
}

// Pulse RB12 only on the steps where the scan selects `dir`, for `reads`
// consecutive activations, without releasing in between (maintien inclus).
static void hold_dir(int dir, int reads) {
    int c, s;
    for (c = 0; c < reads; c++)
        for (s = 0; s < REMOTE_DIR_COUNT; s++) {
            PORTBbits.RB12 = (s == dir) ? 1 : 0;
            remote_step();
        }
}

// Simulate a full button press: hold, then release (one full scan cycle)
static void pulse_dir(int dir, int reads) {
    int s;
    hold_dir(dir, reads);
    PORTBbits.RB12 = 0;
    for (s = 0; s < REMOTE_DIR_COUNT; s++)
        remote_step();
}

static size_t drain_output(char *out, size_t cap) {
    size_t n = 0;
    while (cord_connection_output_size() > 0 && n + 1 < cap)
        out[n++] = (char) cord_connection_output_pull();
    out[n] = 0;
    return n;
}

static void run_tests(void) {
    char out[512];

    set_callback_get_time_ms(&cb_get_time_ms);
    set_callback_toggle_interrupts(&cb_toggle_interrupts);
    set_callback_start_clean(&cb_start_clean);
    set_callback_start_dock(&cb_start_dock);
    set_callback_stop_all(&cb_stop_all);

    // no IR activity -> nothing happens
    reset_all();
    pulse_dir(-1, 5); // pin never active
    CHECK_EQ_INT(remote_last_dir(), -1);
    CHECK_EQ_INT(clean_count + dock_count + stop_count, 0);
    CHECK(drain_output(out, sizeof(out)) == 0);

    // debounce: fewer than REMOTE_DEBOUNCE_READS activations -> no event
    reset_all();
    pulse_dir(REMOTE_ACT_CLEAN, 2);
    CHECK_EQ_INT(clean_count, 0);
    CHECK_EQ_INT(remote_last_dir(), -1);

    // clean button (front sensor): event + hw_start_clean, exactly once
    reset_all();
    hold_dir(REMOTE_ACT_CLEAN, 3);
    CHECK_EQ_INT(clean_count, 1);
    CHECK_EQ_INT(remote_last_dir(), REMOTE_ACT_CLEAN);
    CHECK(drain_output(out, sizeof(out)) > 0);
    CHECK(strstr(out, "\"e\":\"remote\"") != NULL);
    CHECK(strstr(out, "\"dir\":3") != NULL);
    // holding the button longer (no release) must not re-fire (edge only)
    hold_dir(REMOTE_ACT_CLEAN, 5);
    CHECK_EQ_INT(clean_count, 1);

    // after release, the same button fires again
    PORTBbits.RB12 = 0;
    {
        int s;
        for (s = 0; s < REMOTE_DIR_COUNT; s++)
            remote_step();
    }
    pulse_dir(REMOTE_ACT_CLEAN, 3);
    CHECK_EQ_INT(clean_count, 2);

    // dock button -> hw_start_dock
    reset_all();
    pulse_dir(REMOTE_ACT_DOCK, 3);
    CHECK_EQ_INT(dock_count, 1);
    CHECK_EQ_INT(remote_last_dir(), REMOTE_ACT_DOCK);

    // power button while IDLE -> stop_all + MODE_SLEEPING (extinction)
    reset_all();
    cord_mode = MODE_IDLE;
    pulse_dir(REMOTE_ACT_POWER, 3);
    CHECK_EQ_INT(stop_count, 1);
    CHECK_EQ_INT(cord_mode, MODE_SLEEPING);

    // power button while SLEEPING -> wake to MODE_IDLE (allumage)
    pulse_dir(REMOTE_ACT_POWER, 3);
    CHECK_EQ_INT(cord_mode, MODE_IDLE);

    // an unmapped direction only emits the event, no action
    reset_all();
    pulse_dir(REMOTE_DIR_FRONT_LEFT, 3);
    CHECK_EQ_INT(remote_last_dir(), REMOTE_DIR_FRONT_LEFT);
    CHECK_EQ_INT(clean_count + dock_count + stop_count, 0);
    CHECK(drain_output(out, sizeof(out)) > 0);
    CHECK(strstr(out, "\"dir\":4") != NULL);
}

TEST_MAIN()
