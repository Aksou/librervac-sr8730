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

// Host unit tests for navigation.c (Phase 3): closed-loop moves (3.1),
// safety reactions (3.2), coverage strategy (3.3), IR-dock homing (3.4)
// and the mode machine (3.5).
//
// A tiny kinematic model drives the loop: each millisecond, the wheel
// speeds follow the speed/turn goals (perfect low-level servo, the PI loop
// of cord_wheels_step is a separate layer), converted to encoder ticks and
// fed through cord_event_encoder() -> odometry_step() -> navigation_step(),
// like the firmware main loop does.

#include "test_framework.h"

#include <string.h>
#include <math.h>
#include "xc.h"
#include "../navigation.h"
#include "../odometry.h"
#include "../params.h"
#include "../sensors.h"
#include "../bumper.h"
#include "../cordlib/cord_wheels.h"
#include "../cordlib/cord_motors.h"
#include "../cordlib/cord_hw.h"
#include "../cordlib/cord_cordlib.h"
#include "../cordlib/cord_connection.h"

#define REV_METERS (2.0 * M_PI * WHEEL_RADIUS)

static uint_fast32_t sim_time_ms = 1000;
static uint_fast32_t cb_get_time_ms(void) {
    return sim_time_ms;
}

static void cb_toggle_interrupts(bool enable) {
    (void) enable;
}

static float motor_throttle[QUASI_MOTOR_LAST];
static void cb_set_motor_throttle(cord_motor_type motor, float throttle) {
    motor_throttle[motor] = throttle;
}

static bool sim_docked;
static bool cb_is_docked(void) {
    return sim_docked;
}

static float sim_battery = 1.0f;
static float cb_battery_status(void) {
    return sim_battery;
}

// bumper.c internals (debounce state) reset between tests
extern bool pressed_left;
extern bool pressed_right;
extern uint_fast32_t moment_left;
extern uint_fast32_t moment_right;

static float ticks_per_meter;
static float acc_l, acc_r;

static void drain_output(char *out, size_t max) {
    size_t n = 0;
    while (cord_connection_output_size() > 0 && n + 1 < max)
        out[n++] = (char) cord_connection_output_pull();
    out[n] = 0;
}

static int count_events(const char *out, const char *event) {
    int count = 0;
    const char *p;
    char needle[40];
    sprintf(needle, "\"e\":\"%s\"", event);
    for (p = out; (p = strstr(p, needle)) != NULL; p++)
        count++;
    return count;
}

// Advance the simulated world by ms milliseconds (1 ms resolution).
// Wheel speeds track the current goals (perfect servo model).
static void run_ms(uint_fast32_t ms) {
    uint_fast32_t i;
    for (i = 0; i < ms; i++) {
        float v = cord_get_speed_goal();
        float w = cord_get_turn_goal();
        float vl = v - w * WHEEL_GAP / 2.0f;
        float vr = v + w * WHEEL_GAP / 2.0f;
        int tl, tr;
        sim_time_ms++;
        acc_l += vl * ticks_per_meter / 1000.0f;
        acc_r += vr * ticks_per_meter / 1000.0f;
        tl = (int) floorf(acc_l);
        tr = (int) floorf(acc_r);
        acc_l -= tl;
        acc_r -= tr;
        if (tl != 0)
            cord_event_encoder(WHEEL_LEFT, tl);
        if (tr != 0)
            cord_event_encoder(WHEEL_RIGHT, tr);
        odometry_step();
        bumper_step();
        sensors_step();
        navigation_step();
    }
}

static void reset_all(void) {
    size_t i;
    nav_stop_all();
    cord_wheels_reset_ticks();
    odometry_reset();
    for (i = 0; i < QUASI_MOTOR_LAST; i++)
        motor_throttle[i] = 0;
    acc_l = acc_r = 0;
    sim_docked = false;
    sim_battery = 1.0f;
    pressed_left = pressed_right = false;
    moment_left = moment_right = 0;
    // safety pins inactive: cliff HIGH-active -> low; lift LOW-active -> high;
    // bumper LOW-active -> high; dock IR LOW-active -> high
    PORTBbits.RB8 = PORTBbits.RB10 = PORTBbits.RB11 = 0;
    PORTDbits.RD6 = PORTDbits.RD7 = 1;
    PORTGbits.RG9 = PORTGbits.RG15 = 1;
    PORTAbits.RA14 = PORTAbits.RA15 = 1;
    PORTFbits.RF6 = 1; PORTEbits.RE8 = 1; // rear IR receivers inactive
    PORTAbits.RA10 = 0; PORTGbits.RG8 = 0; // mid IR receivers inactive
    sim_time_ms += 200; // keep the clock monotonic for the debounce windows
    run_ms(250);        // let all debounces settle on the inactive levels
    while (cord_connection_input_size() > 0)
        cord_connection_input_pull();
    while (cord_connection_output_size() > 0)
        cord_connection_output_pull();
}

static void run_tests(void) {
    char out[1024];

    set_callback_get_time_ms(&cb_get_time_ms);
    set_callback_toggle_interrupts(&cb_toggle_interrupts);
    set_callback_set_motor_throttle(&cb_set_motor_throttle);
    set_callback_is_docked(&cb_is_docked);
    set_callback_get_battery_status(&cb_battery_status);
    ticks_per_meter = WHEEL_ENCODER_TICKS_PER_REV / REV_METERS;
    cord_wheels_set_ticks_per_meter(ticks_per_meter);
    cord_wheels_set_wheel_gap(WHEEL_GAP);
    cord_wheels_set_move_callbacks(&nav_move, &nav_move_arc);

    // --- 3.1 closed-loop straight move ---
    reset_all();
    nav_move(0.5f);
    CHECK_EQ_INT(nav_get_state(), NAV_MOVE);
    run_ms(6000);
    CHECK_EQ_INT(nav_get_state(), NAV_IDLE);
    CHECK_NEAR(odometry_get_x(), 0.5, 0.05);
    CHECK_NEAR(odometry_get_y(), 0.0, 0.05);
    CHECK_NEAR(odometry_get_theta(), 0.0, 0.05);
    CHECK_NEAR(motor_throttle[WHEEL_LEFT], 0.0, 0.05);
    CHECK_NEAR(motor_throttle[WHEEL_RIGHT], 0.0, 0.05);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(count_events(out, "move-finished"), 1);

    // --- 3.1 closed-loop backward move ---
    reset_all();
    nav_move(-0.3f);
    run_ms(6000);
    CHECK_EQ_INT(nav_get_state(), NAV_IDLE);
    CHECK_NEAR(odometry_get_x(), -0.3, 0.05);

    // --- 3.1 closed-loop turn in place ---
    reset_all();
    nav_turn((float) M_PI / 2.0f);
    run_ms(6000);
    CHECK_EQ_INT(nav_get_state(), NAV_IDLE);
    CHECK_NEAR(odometry_get_theta(), M_PI / 2.0, 0.06);
    CHECK_NEAR(odometry_get_x(), 0.0, 0.05);

    // --- 3.1 arc: distance + heading change ---
    reset_all();
    nav_move_arc(0.6f, 0.5f); // angle = 0.6/0.5 = 1.2 rad
    run_ms(10000);
    CHECK_EQ_INT(nav_get_state(), NAV_IDLE);
    CHECK_NEAR(odometry_get_theta(), 1.2, 0.08);

    // --- 3.2 cliff aborts the current move ---
    reset_all();
    nav_move(1.0f);
    run_ms(500);
    CHECK_EQ_INT(nav_get_state(), NAV_MOVE);
    PORTBbits.RB10 = 1; // middle cliff sensor, active HIGH
    run_ms(300);        // past the 20 ms sensor debounce
    CHECK_EQ_INT(nav_get_state(), NAV_IDLE);
    CHECK_NEAR(motor_throttle[WHEEL_LEFT], 0.0, 0.001);
    CHECK_NEAR(motor_throttle[WHEEL_RIGHT], 0.0, 0.001);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(count_events(out, "cliff"), 1);
    CHECK_EQ_INT(count_events(out, "move-aborted"), 1);
    PORTBbits.RB10 = 0; // release the sensor
    run_ms(300);

    // --- 3.2 bumper aborts the move (mode IDLE -> no recover) ---
    reset_all();
    nav_move(1.0f);
    run_ms(500);
    PORTGbits.RG9 = 0; // left bumper pressed (active LOW)
    run_ms(300);       // past the 100 ms bumper debounce
    CHECK_EQ_INT(nav_get_state(), NAV_IDLE);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(count_events(out, "bump"), 1);
    CHECK_EQ_INT(count_events(out, "move-aborted"), 1);
    PORTGbits.RG9 = 1;
    run_ms(300);

    // --- 3.3 clean: coverage starts in MODE_WORKING with cleaning motors ---
    reset_all();
    nav_start_clean();
    CHECK_EQ_INT(cord_mode, MODE_WORKING);
    CHECK(nav_is_busy());
    CHECK_NEAR(motor_throttle[VACUUM], 1.0, 0.001);
    CHECK_NEAR(motor_throttle[BRUSH_MAIN], 1.0, 0.001);
    run_ms(200);
    CHECK_EQ_INT(nav_get_state(), NAV_MOVE); // first spiral segment running
    drain_output(out, sizeof(out));
    CHECK(strstr(out, "\"e\":\"mode\"") != NULL);
    CHECK(strstr(out, "working") != NULL);

    // --- 3.3 bump while WORKING -> recover (back up) then resume ---
    run_ms(500);
    PORTGbits.RG9 = 0; // bump!
    run_ms(300);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(count_events(out, "move-aborted"), 1);
    CHECK_EQ_INT(nav_get_state(), NAV_MOVE); // recovering = backing up
    PORTGbits.RG9 = 1; // obstacle cleared
    run_ms(4000);      // back up 0.15 m then resume the coverage sequence
    CHECK_EQ_INT(cord_mode, MODE_WORKING);
    CHECK(nav_is_busy());
    nav_stop_all();
    CHECK_EQ_INT(cord_mode, MODE_IDLE);
    CHECK_NEAR(motor_throttle[VACUUM], 0.0, 0.001);

    // --- 3.4 homing: search -> approach -> docked ---
    reset_all();
    nav_start_dock();
    CHECK_EQ_INT(cord_mode, MODE_DOCKING);
    CHECK_EQ_INT(nav_get_state(), NAV_DOCK);
    run_ms(500);
    CHECK_NEAR(cord_get_turn_goal(), NAV_DOCK_SEARCH_W, 0.001); // rotating, no IR yet
    PORTAbits.RA14 = 0; // dock IR beacon seen on the left receiver
    run_ms(500);
    CHECK_NEAR(cord_get_speed_goal(), NAV_DOCK_SPEED, 0.001); // approaching
    sim_docked = true;
    run_ms(200);
    CHECK_EQ_INT(nav_get_state(), NAV_IDLE);
    CHECK_EQ_INT(cord_mode, MODE_IDLE);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(count_events(out, "docked"), 1);

    // --- 3.4 low battery while WORKING triggers homing automatically ---
    reset_all();
    nav_start_clean();
    run_ms(300);
    CHECK_EQ_INT(cord_mode, MODE_WORKING);
    sim_battery = NAV_BATTERY_LOW / 2.0f;
    run_ms(100);
    CHECK_EQ_INT(cord_mode, MODE_DOCKING);
    CHECK_EQ_INT(nav_get_state(), NAV_DOCK);
    sim_battery = 1.0f;
    nav_stop_all();

    // --- 3.5 mode transitions stop the wheels when leaving WORKING/DOCKING ---
    reset_all();
    nav_start_clean();
    run_ms(500);
    CHECK(cord_get_speed_goal() != 0 || cord_get_turn_goal() != 0);
    cord_set_mode(MODE_IDLE);
    CHECK_NEAR(motor_throttle[WHEEL_LEFT], 0.0, 0.001);
    CHECK_NEAR(motor_throttle[WHEEL_RIGHT], 0.0, 0.001);
    drain_output(out, sizeof(out));
    CHECK(strstr(out, "\"mode\":\"idle\"") != NULL);
}

TEST_MAIN()
