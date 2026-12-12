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

#pragma once

#include <stdint.h>
#include "cord_motors.h"

void cord_wheels_step();

// Encoder tick accounting (fed by cord_event_encoder from the HAL)
void cord_wheels_set_ticks_per_meter(float ticks_per_meter);
void cord_wheels_set_wheel_gap(float gap_m); // distance between wheels (m)
int32_t cord_wheels_get_ticks(cord_motor_type motor);
void cord_wheels_reset_ticks(void);

// High-level: linear speed goal (m/s) and angular speed goal (rad/s).
// The per-wheel PI loop tracks speed_goal +/- turn_goal * gap / 2.
float cord_get_speed_current();
void cord_set_speed_goal(float speed);
float cord_get_speed_goal();
void cord_set_turn_goal(float turn);
float cord_get_turn_goal();

// External
// cord_stop_moving() zeroes both goals and both wheel throttles.
void cord_stop_moving();
// cord_move/cord_move_arc delegate to the callbacks registered with
// cord_wheels_set_move_callbacks() (Phase 3.1: closed-loop moves driven
// by odometry in the firmware layer). Without callbacks they only set a
// raw speed goal as a fallback.
void cord_wheels_set_move_callbacks(void (*move_cb)(float), void (*arc_cb)(float, float));
void cord_move(float length);
void cord_move_arc(float length, float radius);
