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

// Host unit test for the hardware watchdog (phase 0.5.1):
// the main loop step() must kick the watchdog (ClearWDT) on EVERY
// iteration, otherwise a hang would reset the MCU after ~2 s.
//
// main.c is compiled with -Dmain=firmware_main (see Makefile) so this
// test can link against the real firmware step().

#include "test_framework.h"

#include "xc.h"

void step(void);

static void run_tests(void) {
    unsigned int before;
    int i;

    // watchdog is kicked once per step() call
    sim_wdt_clears = 0;
    for (i = 0; i < 10; i++) {
        before = sim_wdt_clears;
        step();
        CHECK_EQ_INT(sim_wdt_clears, before + 1);
    }

    // after 10 iterations, exactly 10 kicks
    CHECK_EQ_INT(sim_wdt_clears, 10);
}

TEST_MAIN()
