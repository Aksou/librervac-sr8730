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

// Odometry (2.2): differential integration of the wheel encoder ticks.
// The gyroscope (imu.h, CruizCore R1050K — task 2.6) will later be fused
// here to bound the angular drift; until its UART pins/baud are identified
// (docs/audit-hardware.md), theta comes from the encoders alone.

#include "odometry.h"
#include "params.h"
#include "cordlib/cord_wheels.h"
#include "cordlib/cord_protocol.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static float odo_x;
static float odo_y;
static float odo_theta;
static int32_t last_ticks_left;
static int32_t last_ticks_right;

static float wrap_angle(float a) {
    while (a > (float)M_PI)
        a -= (float)(2.0 * M_PI);
    while (a < (float)-M_PI)
        a += (float)(2.0 * M_PI);
    return a;
}

void odometry_reset() {
    odo_x = 0;
    odo_y = 0;
    odo_theta = 0;
    last_ticks_left = cord_wheels_get_ticks(WHEEL_LEFT);
    last_ticks_right = cord_wheels_get_ticks(WHEEL_RIGHT);
}

void odometry_step() {
    int32_t ticks_left = cord_wheels_get_ticks(WHEEL_LEFT);
    int32_t ticks_right = cord_wheels_get_ticks(WHEEL_RIGHT);
    int32_t d_left = ticks_left - last_ticks_left;
    int32_t d_right = ticks_right - last_ticks_right;
    last_ticks_left = ticks_left;
    last_ticks_right = ticks_right;

    if (d_left == 0 && d_right == 0)
        return;

    float dist_per_tick = (float)(2.0 * M_PI * WHEEL_RADIUS) / WHEEL_ENCODER_TICKS_PER_REV;
    float d_l = d_left * dist_per_tick;
    float d_r = d_right * dist_per_tick;
    float d_center = (d_l + d_r) / 2.0f;
    float d_theta = (d_r - d_l) / WHEEL_GAP;

    // Midpoint heading for a better integration of curved paths
    float heading = odo_theta + d_theta / 2.0f;
    odo_x += d_center * cosf(heading);
    odo_y += d_center * sinf(heading);
    odo_theta = wrap_angle(odo_theta + d_theta);
}

float odometry_get_x() {
    return odo_x;
}

float odometry_get_y() {
    return odo_y;
}

float odometry_get_theta() {
    return odo_theta;
}

void odometry_report() {
    cord_write_packet(80, JSON({"c":"position","x":%f,"y":%f,"theta":%f}),
            (double) odo_x, (double) odo_y, (double) odo_theta);
}
