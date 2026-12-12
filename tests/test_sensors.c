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

// Host unit tests for the Phase 2 safety sensors (2.3/2.4/2.5):
// cliff sensors (RB8/RB10/RB11, active HIGH), wheel lift (RD6/RD7,
// active LOW) and dock IR receivers (RA14/RA15 + rear + mid).

#include "test_framework.h"

#include <string.h>
#include "xc.h"
#include "../sensors.h"
#include "../cordlib/cord_connection.h"
#include "../cordlib/cord_hw.h"
#include "../cordlib/cord_motors.h"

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

static void drain_output(char *out, size_t max) {
    size_t n = 0;
    while (cord_connection_output_size() > 0 && n + 1 < max)
        out[n++] = (char) cord_connection_output_pull();
    out[n] = 0;
}

static int count_events(const char *out, const char *event) {
    int count = 0;
    const char *p;
    char needle[32];
    sprintf(needle, "\"e\":\"%s\"", event);
    for (p = out; (p = strstr(p, needle)) != NULL; p++)
        count++;
    return count;
}

// Advance time past the debounce window and run one step with the given pins.
static void settle(uint_fast32_t advance_ms) {
    sim_time_ms += advance_ms;
    sensors_step();
}

static void reset_all(void) {
    size_t i;
    // sim_time_ms is intentionally NOT reset: the debounce windows inside
    // sensors.c are monotonic, so the simulated clock must never go back.
    for (i = 0; i < QUASI_MOTOR_LAST; i++)
        motor_throttle[i] = 0.5f; // pretend everything is running
    // all safety pins inactive: cliff HIGH-active -> low; lift LOW-active -> high;
    // dock IR LOW-active -> high
    PORTBbits.RB8 = 0; PORTBbits.RB10 = 0; PORTBbits.RB11 = 0;
    PORTDbits.RD6 = 1; PORTDbits.RD7 = 1;
    PORTAbits.RA14 = 1; PORTAbits.RA15 = 1;
    PORTFbits.RF6 = 1; PORTEbits.RE8 = 1;
    PORTAbits.RA10 = 0; PORTGbits.RG8 = 0;
    while (cord_connection_input_size() > 0)
        cord_connection_input_pull();
    while (cord_connection_output_size() > 0)
        cord_connection_output_pull();
}

static void run_tests(void) {
    char out[512];

    set_callback_get_time_ms(&cb_get_time_ms);
    set_callback_toggle_interrupts(&cb_toggle_interrupts);
    set_callback_set_motor_throttle(&cb_set_motor_throttle);

    // --- 2.3 cliff sensor: middle (RB10, active HIGH) ---
    reset_all();
    settle(100); // let the initial state settle
    drain_output(out, sizeof(out));
    PORTBbits.RB10 = 1; // cliff detected
    settle(100);        // past the debounce window
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(count_events(out, "cliff"), 1);
    CHECK(strstr(out, "\"sensor\":1") != NULL); // middle = index 1
    // safety stop: every motor at 0
    CHECK_NEAR(motor_throttle[WHEEL_LEFT], 0.0, 0.0001);
    CHECK_NEAR(motor_throttle[WHEEL_RIGHT], 0.0, 0.0001);
    CHECK_NEAR(motor_throttle[VACUUM], 0.0, 0.0001);
    CHECK_NEAR(motor_throttle[BRUSH_MAIN], 0.0, 0.0001);
    // holding the sensor must not re-emit
    settle(100);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(count_events(out, "cliff"), 0);
    // release then trigger again -> new event; left sensor = index 0
    PORTBbits.RB10 = 0;
    settle(100);
    drain_output(out, sizeof(out));
    PORTBbits.RB11 = 1;
    settle(100);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(count_events(out, "cliff"), 1);
    CHECK(strstr(out, "\"sensor\":0") != NULL);
    // bounce faster than the debounce window is rejected
    PORTBbits.RB11 = 0;
    settle(100);
    drain_output(out, sizeof(out));
    PORTBbits.RB8 = 1; settle(5);
    PORTBbits.RB8 = 0; settle(5);
    PORTBbits.RB8 = 1; settle(5);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(count_events(out, "cliff"), 0);
    settle(100);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(count_events(out, "cliff"), 1);

    // --- 2.4 wheel lift: left (RD6, active LOW) ---
    reset_all();
    settle(100);
    drain_output(out, sizeof(out));
    PORTDbits.RD6 = 0; // left wheel lifted
    settle(100);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(count_events(out, "wheel-lift"), 1);
    CHECK(strstr(out, "\"wheel\":\"left\"") != NULL);
    // Phase 3.2: wheel-lift is an emergency stop — BOTH wheels go to 0
    CHECK_NEAR(motor_throttle[WHEEL_LEFT], 0.0, 0.0001);
    CHECK_NEAR(motor_throttle[WHEEL_RIGHT], 0.0, 0.0001);
    // right wheel lift
    reset_all();
    settle(100);
    drain_output(out, sizeof(out));
    PORTDbits.RD7 = 0;
    settle(100);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(count_events(out, "wheel-lift"), 1);
    CHECK(strstr(out, "\"wheel\":\"right\"") != NULL);
    CHECK_NEAR(motor_throttle[WHEEL_RIGHT], 0.0, 0.0001);

    // --- 2.5 dock IR receivers ---
    reset_all();
    settle(100);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(dock_ir_get(), 0);
    PORTAbits.RA14 = 0; // docking receiver left, active LOW
    settle(50);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(dock_ir_get(), 0x01);
    CHECK_EQ_INT(count_events(out, "dock-ir"), 1);
    PORTAbits.RA15 = 0; // docking receiver right
    settle(50);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(dock_ir_get(), 0x03);
    CHECK_EQ_INT(count_events(out, "dock-ir"), 1); // one event per change
    // stable state -> no new event
    settle(50);
    drain_output(out, sizeof(out));
    CHECK_EQ_INT(count_events(out, "dock-ir"), 0);
}

TEST_MAIN()
