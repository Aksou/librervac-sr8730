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

// Host unit tests for wheels.c (2.1): quadrature decoding of the wheel
// encoders. Encoder pins: left = RD8/RD9, right = RD11/RD10.

#include "test_framework.h"

#include <string.h>
#include "xc.h"
#include "../wheels.h"
#include "../cordlib/cord_wheels.h"
#include "../cordlib/cord_hw.h"

static uint_fast32_t sim_time_ms;
static uint_fast32_t cb_get_time_ms(void) {
    return sim_time_ms;
}

static void cb_toggle_interrupts(bool enable) {
    (void) enable;
}

// Drive one full quadrature cycle. dir=+1: 00->10->11->01->00 (4 forward
// ticks), dir=-1: the reverse sequence (4 backward ticks).
static void quad_cycle(int left_a, int left_b, int right_a, int right_b, int dir) {
    static const int seq[4][2] = { {1,0}, {1,1}, {0,1}, {0,0} };
    int i;
    for (i = 0; i < 4; i++) {
        int j = dir > 0 ? i : 3 - i;
        PORTDbits.RD8 = left_a ? seq[j][0] : 0;
        PORTDbits.RD9 = left_b ? seq[j][1] : 0;
        PORTDbits.RD11 = right_a ? seq[j][0] : 0;
        PORTDbits.RD10 = right_b ? seq[j][1] : 0;
        wheels_step();
    }
}

static void reset_all(void) {
    sim_time_ms = 1000;
    PORTDbits.RD8 = PORTDbits.RD9 = PORTDbits.RD10 = PORTDbits.RD11 = 0;
    setup_wheels(); // latch the initial pin levels as the decoder state
    cord_wheels_reset_ticks();
}

static void run_tests(void) {
    set_callback_get_time_ms(&cb_get_time_ms);
    set_callback_toggle_interrupts(&cb_toggle_interrupts);

    // left wheel forward: 2 cycles = +8 ticks
    reset_all();
    quad_cycle(1, 1, 0, 0, +1);
    quad_cycle(1, 1, 0, 0, +1);
    CHECK_EQ_INT(cord_wheels_get_ticks(WHEEL_LEFT), 8);
    CHECK_EQ_INT(cord_wheels_get_ticks(WHEEL_RIGHT), 0);

    // left wheel backward: the reverse cycle starts at 00 (no edge), so
    // it yields -3 ticks: 8 - 3 = 5
    quad_cycle(1, 1, 0, 0, -1);
    CHECK_EQ_INT(cord_wheels_get_ticks(WHEEL_LEFT), 5);

    // right wheel forward only
    reset_all();
    quad_cycle(0, 0, 1, 1, +1);
    CHECK_EQ_INT(cord_wheels_get_ticks(WHEEL_RIGHT), 4);
    CHECK_EQ_INT(cord_wheels_get_ticks(WHEEL_LEFT), 0);

    // both wheels: 2 forward cycles (+8) then 1 backward cycle (-3) = +5
    reset_all();
    quad_cycle(1, 1, 1, 1, +1);
    quad_cycle(1, 1, 1, 1, +1);
    quad_cycle(1, 1, 1, 1, -1);
    CHECK_EQ_INT(cord_wheels_get_ticks(WHEEL_LEFT), 5);
    CHECK_EQ_INT(cord_wheels_get_ticks(WHEEL_RIGHT), 5);

    // jitter on a single channel without a full quadrature sequence must
    // not accumulate ticks: 00->10->00 is +1 then -1
    reset_all();
    PORTDbits.RD8 = 1; wheels_step();
    PORTDbits.RD8 = 0; wheels_step();
    CHECK_EQ_INT(cord_wheels_get_ticks(WHEEL_LEFT), 0);
}

TEST_MAIN()
