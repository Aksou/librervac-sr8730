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

#include "cord_motors.h"
#include <stdint.h>
#include <stdbool.h>

void set_callback_setup(void (*callback)(void));
void hw_setup();

void set_callback_step(void (*callback)(void));
void hw_step();

void set_callback_toggle_interrupts(void (*callback)(bool));
void hw_toggle_interrupts(bool enable);

void set_callback_process_beeps(void (*callback)());
void hw_process_beeps();

void set_callback_set_motor_throttle(void (*callback)(cord_motor_type, float));
void hw_set_motor_throttle(cord_motor_type motor, float throttle);

void set_callback_get_time(float (*callback)(void));
float hw_get_time(); // TODO floats do not have enough precision

// this is less universal but obviously it is much faster
void set_callback_get_time_ms(uint_fast32_t(*callback)(void));
uint_fast32_t hw_get_time_ms();

void set_callback_get_battery_voltage(float (*callback)(void));
float hw_get_battery_voltage();

void set_callback_get_battery_status(float (*callback)(void));
float hw_get_battery_status();

void set_callback_get_battery_current(float (*callback)(void));
float hw_get_battery_current();

void set_callback_get_battery_temperature(float (*callback)(void));
float hw_get_battery_temperature();

void set_callback_get_version(const char* (*callback)(void));
const char* hw_get_version();

// Emits the current pose over CORD (Phase 2 odometry, command "position")
void set_callback_report_position(void (*callback)(void));
void hw_report_position();

// Phase 3: dock state (homing 3.4) and high-level commands (3.3/3.4/3.5)
void set_callback_is_docked(bool (*callback)(void));
bool hw_is_docked();

void set_callback_start_clean(void (*callback)(void));
void hw_start_clean();

void set_callback_start_dock(void (*callback)(void));
void hw_start_dock();

void set_callback_stop_all(void (*callback)(void));
void hw_stop_all();

// Phase 4a: dump de la carte de session sur CORD (commande "map")
void set_callback_report_map(void (*callback)(void));
void hw_report_map();

// Diagnostic hardware (diag.c) : dump des pins (commande "pins") et
// sélection du multiplexeur IR (commande {"c":"mux","n":N})
void set_callback_report_pins(void (*callback)(void));
void hw_report_pins();
void set_callback_mux_select(void (*callback)(int));
void hw_mux_select(int n);
