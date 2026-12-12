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

#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>

#include "cord_wheels.h"
#include "cord_motors.h"
#include "cord_hw.h"
#include "cord_protocol.h"

// PI gains for the wheel speed loop (2.7). Error is in m/s, dt in ms.
#define WHEEL_PI_KP 8.0f
#define WHEEL_PI_KI 0.02f
#define WHEEL_PI_MAX_INTEGRAL 50.0f

// Signed quadrature tick counters, fed by cord_event_encoder() from the HAL.
static int32_t wheel_ticks[QUASI_MOTOR_LAST];
// Encoder resolution, configured by the firmware (see params.h).
static float wheel_ticks_per_meter = 1.0f;

static float speed_current;
static float speed_goal;
static float pi_integral[QUASI_MOTOR_LAST];

static bool moving;
static uint_fast32_t end;

void cord_wheels_set_ticks_per_meter(float ticks_per_meter) {
    if (ticks_per_meter > 0)
        wheel_ticks_per_meter = ticks_per_meter;
}

int32_t cord_wheels_get_ticks(cord_motor_type motor) {
    return wheel_ticks[motor];
}

void cord_wheels_reset_ticks(void) {
    cord_motor_type m;
    for (m = WHEEL_LEFT; m < QUASI_MOTOR_LAST; m++)
        wheel_ticks[m] = 0;
}

void cord_wheels_step() {
    static int32_t prev_ticks[QUASI_MOTOR_LAST];
    static uint_fast32_t last_ms = 0;
    uint_fast32_t now = hw_get_time_ms();
    uint_fast32_t dt = now - last_ms;
    last_ms = now;

    if (dt > 0 && !moving) {
        // Estimate the speed of each wheel from the tick delta since the
        // previous step (m/s), then run a PI loop per wheel towards the
        // goal speed. Skipped while a move placeholder is running.
        cord_motor_type m;
        for (m = WHEEL_LEFT; m <= WHEEL_RIGHT; m++) {
            float delta_ticks = (float)(wheel_ticks[m] - prev_ticks[m]);
            float speed = delta_ticks / wheel_ticks_per_meter / ((float)dt / 1000.0f);
            float error = speed_goal - speed;
            float integral = pi_integral[m] + error * (float)dt;
            float output;
            if (integral > WHEEL_PI_MAX_INTEGRAL)
                integral = WHEEL_PI_MAX_INTEGRAL;
            else if (integral < -WHEEL_PI_MAX_INTEGRAL)
                integral = -WHEEL_PI_MAX_INTEGRAL;
            pi_integral[m] = integral;
            output = WHEEL_PI_KP * error + WHEEL_PI_KI * integral;
            if (output > 1.0f)
                output = 1.0f;
            else if (output < -1.0f)
                output = -1.0f;
            if (speed_goal == 0)
                output = 0;
            cord_set_motor_throttle(m, output);
            if (m == WHEEL_LEFT)
                speed_current = speed;
        }
    }
    {
        cord_motor_type m;
        for (m = WHEEL_LEFT; m <= WHEEL_RIGHT; m++)
            prev_ticks[m] = wheel_ticks[m];
    }

    if (moving && now >= end) {
        cord_stop_moving();
        cord_write_packet(60, JSON({"e":"move-finished"}));
    }
}

/* High-level */
float cord_get_speed_current() {
    return speed_current;
}

void cord_set_speed_goal(float speed) {
    speed_goal = speed;
    if (speed == 0) {
        cord_motor_type m;
        for (m = WHEEL_LEFT; m < QUASI_MOTOR_LAST; m++)
            pi_integral[m] = 0;
        cord_set_motor_throttle(WHEEL_LEFT, 0);
        cord_set_motor_throttle(WHEEL_RIGHT, 0);
    }
}

/* Internal */
void cord_event_encoder(cord_motor_type motor, int delta) {
    if (motor == WHEEL_LEFT || motor == WHEEL_RIGHT)
        wheel_ticks[motor] += delta;
}

void cord_overcurrent(cord_motor_type motor) {
    // TODO do it properly
    switch (motor) {
        case WHEEL_RIGHT:
        case WHEEL_LEFT:
            cord_set_motor_throttle(WHEEL_LEFT, 0);
            cord_set_motor_throttle(WHEEL_RIGHT, 0);
            break;
        case VACUUM:
            cord_set_motor_throttle(VACUUM, 0);
            break;
        default:
            // TODO error
            break;
    }
}

/* External */

// TODO current implementation is a placeholder

// TODO proper system will probably require a PID

void cord_stop_moving() {
    hw_set_motor_throttle(WHEEL_LEFT, 0);
    hw_set_motor_throttle(WHEEL_RIGHT, 0);
    moving = false;
}

void cord_move(float length) {
    if (length > 0) {
        hw_set_motor_throttle(WHEEL_LEFT,  +0.5);
        hw_set_motor_throttle(WHEEL_RIGHT, +0.5);
    } else {
        hw_set_motor_throttle(WHEEL_LEFT,  -0.5);
        hw_set_motor_throttle(WHEEL_RIGHT, -0.5);
    }
    moving = true;
    end = hw_get_time_ms() + 200;
}

void cord_move_arc(float length, float radius) {
    // TODO get rid of placeholders
    if (length < 0.01) {
        if (radius > 0) {
            hw_set_motor_throttle(WHEEL_LEFT,  -0.5);
            hw_set_motor_throttle(WHEEL_RIGHT, +0.5);
        } else {
            hw_set_motor_throttle(WHEEL_LEFT,  +0.5);
            hw_set_motor_throttle(WHEEL_RIGHT, -0.5);
        }
    }
    moving = true;
    end = hw_get_time_ms() + 700 + (rand() % 500);
}
