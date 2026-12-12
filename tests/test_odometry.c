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

// Host unit tests for odometry.c (2.2): differential pose integration.
// Encoder ticks are fed directly through cord_event_encoder(); with
// WHEEL_ENCODER_TICKS_PER_REV = 24 and WHEEL_RADIUS = 0.06 m, one full
// revolution (24 ticks) is 2*pi*0.06 ~= 0.37699 m.

#include "test_framework.h"

#include <string.h>
#include <math.h>
#include "xc.h"
#include "../odometry.h"
#include "../params.h"
#include "../cordlib/cord_wheels.h"
#include "../cordlib/cord_hw.h"
#include "../cordlib/cord_connection.h"

#define REV_METERS (2.0 * M_PI * WHEEL_RADIUS) // distance per 24 ticks

static uint_fast32_t sim_time_ms;
static uint_fast32_t cb_get_time_ms(void) {
    return sim_time_ms;
}

static void cb_toggle_interrupts(bool enable) {
    (void) enable;
}

static void reset_all(void) {
    sim_time_ms = 1000;
    cord_wheels_reset_ticks();
    odometry_reset();
    while (cord_connection_output_size() > 0)
        cord_connection_output_pull();
}

static void run_tests(void) {
    char out[512];
    size_t n;
    double expected;

    set_callback_get_time_ms(&cb_get_time_ms);
    set_callback_toggle_interrupts(&cb_toggle_interrupts);
    cord_wheels_set_ticks_per_meter(WHEEL_ENCODER_TICKS_PER_REV / REV_METERS);

    // straight line forward: both wheels +24 ticks = one revolution
    reset_all();
    cord_event_encoder(WHEEL_LEFT, 24);
    cord_event_encoder(WHEEL_RIGHT, 24);
    odometry_step();
    CHECK_NEAR(odometry_get_x(), REV_METERS, 0.001);
    CHECK_NEAR(odometry_get_y(), 0.0, 0.001);
    CHECK_NEAR(odometry_get_theta(), 0.0, 0.001);

    // straight line backward: x decreases
    reset_all();
    cord_event_encoder(WHEEL_LEFT, -24);
    cord_event_encoder(WHEEL_RIGHT, -24);
    odometry_step();
    CHECK_NEAR(odometry_get_x(), -REV_METERS, 0.001);
    CHECK_NEAR(odometry_get_theta(), 0.0, 0.001);

    // pure rotation in place: left back, right forward -> theta increases
    // d_theta = (d_r - d_l) / WHEEL_GAP = (2 * REV) / 0.3
    reset_all();
    expected = 2.0 * REV_METERS / WHEEL_GAP;
    cord_event_encoder(WHEEL_LEFT, -24);
    cord_event_encoder(WHEEL_RIGHT, 24);
    odometry_step();
    CHECK_NEAR(odometry_get_theta(), expected, 0.001);
    CHECK_NEAR(odometry_get_x(), 0.0, 0.001);
    CHECK_NEAR(odometry_get_y(), 0.0, 0.001);

    // rotation the other way -> negative theta
    reset_all();
    cord_event_encoder(WHEEL_LEFT, 24);
    cord_event_encoder(WHEEL_RIGHT, -24);
    odometry_step();
    CHECK_NEAR(odometry_get_theta(), -expected, 0.001);

    // arc: right wheel only -> forward + turning left
    reset_all();
    cord_event_encoder(WHEEL_RIGHT, 24);
    odometry_step();
    CHECK_NEAR(odometry_get_theta(), REV_METERS / WHEEL_GAP, 0.001);
    CHECK(odometry_get_x() > 0);
    CHECK(odometry_get_y() > 0); // turning left from heading 0

    // incremental integration: two half-steps equal one full step
    reset_all();
    cord_event_encoder(WHEEL_LEFT, 12);
    cord_event_encoder(WHEEL_RIGHT, 12);
    odometry_step();
    cord_event_encoder(WHEEL_LEFT, 12);
    cord_event_encoder(WHEEL_RIGHT, 12);
    odometry_step();
    CHECK_NEAR(odometry_get_x(), REV_METERS, 0.001);

    // no ticks -> pose unchanged
    reset_all();
    cord_event_encoder(WHEEL_LEFT, 24);
    cord_event_encoder(WHEEL_RIGHT, 24);
    odometry_step();
    {
        float x = odometry_get_x(), y = odometry_get_y(), th = odometry_get_theta();
        odometry_step();
        CHECK_NEAR(odometry_get_x(), x, 0.0001);
        CHECK_NEAR(odometry_get_y(), y, 0.0001);
        CHECK_NEAR(odometry_get_theta(), th, 0.0001);
    }

    // theta wrapping: keep turning past pi
    reset_all();
    {
        int i;
        for (i = 0; i < 40; i++) { // 40 * 2*REV/0.3 rad >> pi
            cord_event_encoder(WHEEL_LEFT, -24);
            cord_event_encoder(WHEEL_RIGHT, 24);
            odometry_step();
        }
        CHECK(odometry_get_theta() >= -M_PI - 0.001 && odometry_get_theta() <= M_PI + 0.001);
    }

    // odometry_report emits a CORD position packet
    reset_all();
    cord_event_encoder(WHEEL_LEFT, 24);
    cord_event_encoder(WHEEL_RIGHT, 24);
    odometry_step();
    odometry_report();
    n = 0;
    while (cord_connection_output_size() > 0 && n + 1 < sizeof(out))
        out[n++] = (char) cord_connection_output_pull();
    out[n] = 0;
    CHECK(strstr(out, "\"c\":\"position\"") != NULL);
    CHECK(strstr(out, "\"x\":") != NULL);
}

TEST_MAIN()
