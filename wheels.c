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

// Wheel quadrature encoders (2.1): two channels per wheel on RD8/RD9
// (left) and RD11/RD10 (right). Decoded by polling in wheels_step() —
// a change-notice ISR can replace the polling later without touching
// the decode logic. Each decoded tick is forwarded to cordlib through
// cord_event_encoder() (signed delta), which feeds the odometry (2.2)
// and the speed PI loop (2.7).

#include "wheels.h"
#include "gpio.h"
#include "cordlib/cord_motors.h"
#include <stdbool.h>
#include <stdint.h>

// Quadrature transition table indexed by (prev << 2) | cur, channels A/B.
// +1 = forward, -1 = backward (sign convention to calibrate, see
// docs/calibration.md).
static const int8_t QUAD_TABLE[16] = {
    0, -1, +1,  0,
    +1,  0,  0, -1,
    -1,  0,  0, +1,
    0, +1, -1,  0
};

static uint8_t enc_state_left;
static uint8_t enc_state_right;

static int8_t decode(uint8_t prev, bool a, bool b) {
    uint8_t cur = (a ? 2 : 0) | (b ? 1 : 0);
    int8_t delta = 0;
    if (cur != prev)
        delta = QUAD_TABLE[(prev << 2) | cur];
    return delta;
}

static void read_wheel(cord_motor_type motor, bool enc1, bool enc2, uint8_t *state) {
    uint8_t cur = (enc1 ? 2 : 0) | (enc2 ? 1 : 0);
    int8_t delta = decode(*state, enc1, enc2);
    if (delta != 0) {
        *state = cur;
        cord_event_encoder(motor, delta);
    }
}

void setup_wheels() {
    CONFIGURE_PIN(PIN_WHEEL_LEFT_ENCODER_1, INPUT);
    CONFIGURE_PIN(PIN_WHEEL_LEFT_ENCODER_2, INPUT);
    CONFIGURE_PIN(PIN_WHEEL_RIGHT_ENCODER_1, INPUT);
    CONFIGURE_PIN(PIN_WHEEL_RIGHT_ENCODER_2, INPUT);
    enc_state_left = (READPIN_RAW(PIN_WHEEL_LEFT_ENCODER_1) ? 2 : 0)
                   | (READPIN_RAW(PIN_WHEEL_LEFT_ENCODER_2) ? 1 : 0);
    enc_state_right = (READPIN_RAW(PIN_WHEEL_RIGHT_ENCODER_1) ? 2 : 0)
                    | (READPIN_RAW(PIN_WHEEL_RIGHT_ENCODER_2) ? 1 : 0);
}

void wheels_step() {
    read_wheel(WHEEL_LEFT,
            READPIN_RAW(PIN_WHEEL_LEFT_ENCODER_1),
            READPIN_RAW(PIN_WHEEL_LEFT_ENCODER_2),
            &enc_state_left);
    read_wheel(WHEEL_RIGHT,
            READPIN_RAW(PIN_WHEEL_RIGHT_ENCODER_1),
            READPIN_RAW(PIN_WHEEL_RIGHT_ENCODER_2),
            &enc_state_right);
}
