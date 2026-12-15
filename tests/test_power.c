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

// Host unit tests for power.c (phase 5.1 : entrée/sortie de MODE_SLEEPING).

#include "test_framework.h"

#include <string.h>
#include "xc.h"
#include "../power.h"
#include "../cordlib/cord_hw.h"
#include "../cordlib/cord_cordlib.h"
#include "../cordlib/cord_connection.h"

static uint_fast32_t sim_time_ms;
static bool sim_docked;

static uint_fast32_t cb_get_time_ms(void) {
    return sim_time_ms;
}

static void cb_toggle_interrupts(bool enable) {
    (void) enable;
}

static bool cb_is_docked(void) {
    return sim_docked;
}

static void reset_all(void) {
    sim_time_ms = 1000;
    sim_docked = false;
    cord_mode = MODE_IDLE;
    power_setup();
    while (cord_connection_output_size() > 0)
        cord_connection_output_pull();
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
    set_callback_is_docked(&cb_is_docked);

    // veille : événement "sleep" une seule fois, état asleep
    reset_all();
    CHECK(!power_is_asleep());
    cord_mode = MODE_SLEEPING;
    power_step();
    CHECK(power_is_asleep());
    CHECK(drain_output(out, sizeof(out)) > 0);
    CHECK(strstr(out, "\"e\":\"sleep\"") != NULL);
    power_step(); // rester en veille ne réémet pas l'événement
    CHECK(drain_output(out, sizeof(out)) == 0);

    // réveil : événement "wake", état réveillé
    cord_mode = MODE_IDLE;
    power_step();
    CHECK(!power_is_asleep());
    CHECK(drain_output(out, sizeof(out)) > 0);
    CHECK(strstr(out, "\"e\":\"wake\"") != NULL);

    // réveil automatique sur détection de la base (mise en charge)
    reset_all();
    cord_mode = MODE_SLEEPING;
    power_step();
    CHECK(power_is_asleep());
    drain_output(out, sizeof(out));
    sim_docked = true;
    power_step();
    CHECK_EQ_INT(cord_mode, MODE_IDLE);
    CHECK(!power_is_asleep());

    // hors veille avec base détectée : rien ne se passe
    reset_all();
    sim_docked = true;
    power_step();
    CHECK_EQ_INT(cord_mode, MODE_IDLE);
    CHECK(!power_is_asleep());
    CHECK(drain_output(out, sizeof(out)) == 0);
}

TEST_MAIN()
