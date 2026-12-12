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

#include <stdint.h>
#include <stdbool.h>
#include "main.h"

#include "multiplexer.h"
#include "settings.h"
#include "charging.h"
#include "leds.h"
#include "gpio.h"
#include "cordlib/cord_hw.h"
#include "cordlib/cord_motors.h"
#include "cordlib/cord_sensors.h"

// 38kHz PWM to make infrared stuff happy
// 2000 bits per second
// 5 32-bit packets per second
#define CHARGE_ME_SIGNAL 0x1F8C30CC3ULL // 33-bit "charge me" pattern (see below)
#define CHARGE_ME_BITS   33
// ↑ Yes, that's a 33-bit value! That's what you *have* to send! WTF? Ask Samsung!
// ↓ It is mostly insensetive to changes of these values. Almost any will do.
#define CHARGE_ME_FREQ   5
#define IR_PWM_FREQ      38000   // Commonly used pwm frequency for IR stuff
#define TICKS_PER_BIT    ( (IR_PWM_FREQ) * 2 / 2000 )
#define TICKS_PER_PACKET ( (IR_PWM_FREQ) * 2 / (CHARGE_ME_FREQ) ) // including wait

// --- Lecture des capteurs de navigation (Phase 2) ---

#define SENSOR_DEBOUNCE_MS 20

// dock IR bitmask: bit0 dock left, bit1 dock right, bit2 rear left,
// bit3 rear right, bit4 mid left, bit5 mid right
static uint8_t dock_ir_bits;

void setup_sensors() {
    CONFIGURE_PIN(PIN_DOCKING_RECEIVER_LEFT, INPUT);
    CONFIGURE_PIN(PIN_DOCKING_RECEIVER_RIGHT, INPUT);
    CONFIGURE_PIN(PIN_IR_RECEIVER_REAR_LEFT, INPUT);
    CONFIGURE_PIN(PIN_IR_RECEIVER_REAR_RIGHT, INPUT);
    CONFIGURE_PIN(PIN_RECEIVER_MID_LEFT, INPUT);
    CONFIGURE_PIN(PIN_MID_RECEIVER_R, INPUT);
    CloseTimer1();
    // TODO is Timer1 clocked from FPB?
    OpenTimer1(T1_ON | T1_PS_1_1 | T1_SOURCE_INT, FOSC / FPB_DIV / (IR_PWM_FREQ * 2));
    mT1SetIntPriority(3); // should be same as below
    mT1SetIntSubPriority(0);
    mT1ClearIntFlag();
    mT1IntEnable(1);
    MULSEL(PIN_IR_SENSOR_FRONT); // TODO
}

void __ISR(_TIMER_1_VECTOR, IPL3SOFT) T1Interrupt(void) {
    //static uint_fast8_t current_sensor = 0;
    //if (++current_sensor >= 7) // 7 sensors in total
    //    current_sensor = 0;
    // MULSEL(PIN_IC_SENSORS_X, current_sensor); // TODO
    if (is_docked()) {
        static uint_fast32_t ticks = 0;
        static uint_fast32_t current_bit = 0;

        current_bit = ticks / TICKS_PER_BIT;

        if (current_bit < CHARGE_ME_BITS &&
                CHARGE_ME_SIGNAL & (1ULL << (CHARGE_ME_BITS - current_bit - 1)))
            DIGPIN(PIN_IC_SENSORS_X_OUT, ticks % 2 == 0 ? on : off);
        else
            DIGPIN(PIN_IC_SENSORS_X_OUT, off);

        if (++ticks >= TICKS_PER_PACKET)
            ticks = 0;
    }
    leds_tick(); // TODO any better place to call it?
    mT1ClearIntFlag();
}

// Debounced read of a digital input; returns the accepted (stable) state.
static bool debounce_read(bool pin, bool *state, uint_fast32_t *moment) {
    if (pin != *state) {
        if (hw_get_time_ms() > *moment + SENSOR_DEBOUNCE_MS) {
            *state = pin;
            *moment = hw_get_time_ms();
        }
    } else {
        *moment = hw_get_time_ms();
    }
    return *state;
}

static void stop_all_motors() {
    cord_motor_type m;
    for (m = WHEEL_LEFT; m < QUASI_MOTOR_LAST; m++)
        cord_set_motor_throttle(m, 0);
}

// Edge-detected debounced read: returns true once per transition to the
// new accepted state.
static bool debounce_edge(bool pin, bool *state, uint_fast32_t *moment) {
    bool prev = *state;
    debounce_read(pin, state, moment);
    return *state != prev;
}

// File-scope so navigation can query the latched safety state (Phase 3.2)
static bool cliff_state[3];
static uint_fast32_t cliff_moment[3];
static bool lifted_left;
static bool lifted_right;
static uint_fast32_t lift_moment_left;
static uint_fast32_t lift_moment_right;

bool sensors_safety_active() {
    return cliff_state[0] || cliff_state[1] || cliff_state[2]
        || lifted_left || lifted_right;
}

static void cliff_step() {
    bool pins[3];
    int i;
    pins[0] = READPIN(PIN_SENSOR_BOTTOM_LEFT);
    pins[1] = READPIN(PIN_SENSOR_BOTTOM_MIDDLE);
    pins[2] = READPIN(PIN_SENSOR_BOTTOM_RIGHT);
    for (i = 0; i < 3; i++) {
        // active HIGH: any triggered cliff sensor stops everything (2.3)
        if (debounce_edge(pins[i], &cliff_state[i], &cliff_moment[i]) && cliff_state[i]) {
            stop_all_motors();
            cord_event_cliff(i);
        }
    }
}

static void wheel_lift_step() {
    // active LOW: READPIN is true when the pin is at the active level (2.4)
    if (debounce_edge(READPIN(PIN_WHEEL_LIFT_LEFT), &lifted_left, &lift_moment_left) && lifted_left) {
        cord_set_motor_throttle(WHEEL_LEFT, 0);
        cord_event_wheel_lift(true);
    }
    if (debounce_edge(READPIN(PIN_WHEEL_LIFT_RIGHT), &lifted_right, &lift_moment_right) && lifted_right) {
        cord_set_motor_throttle(WHEEL_RIGHT, 0);
        cord_event_wheel_lift(false);
    }
}

static void dock_ir_step() {
    uint8_t bits = 0;
    if (READPIN(PIN_DOCKING_RECEIVER_LEFT))        bits |= 0x01;
    if (READPIN(PIN_DOCKING_RECEIVER_RIGHT))       bits |= 0x02;
    if (!READPIN_RAW(PIN_IR_RECEIVER_REAR_LEFT))   bits |= 0x04;
    if (!READPIN_RAW(PIN_IR_RECEIVER_REAR_RIGHT))  bits |= 0x08;
    if (READPIN_RAW(PIN_RECEIVER_MID_LEFT))        bits |= 0x10;
    if (READPIN_RAW(PIN_MID_RECEIVER_R))           bits |= 0x20;
    if (bits != dock_ir_bits) {
        dock_ir_bits = bits;
        cord_event_dock_ir(bits); // 2.5: base du homing (Phase 3.4)
    }
}

void sensors_step() {
    cliff_step();
    wheel_lift_step();
    dock_ir_step();
}

uint8_t dock_ir_get() {
    return dock_ir_bits;
}
