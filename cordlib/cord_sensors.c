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

#include "cord_sensors.h"
#include "cord_wheels.h"
#include "cord_protocol.h"

void cord_event_cliff(int sensor) {
    // Phase 3.2: cliff = emergency stop + CORD event
    cord_stop_moving();
    cord_write_packet(50, JSON({"e":"cliff","sensor":%d}), sensor);
}

void cord_event_wheel_lift(bool left) {
    // Phase 3.2: wheel lift = emergency stop + CORD event
    cord_stop_moving();
    cord_write_packet(50, JSON({"e":"wheel-lift","wheel":"%s"}), left ? "left" : "right");
}

void cord_event_dock_ir(uint8_t bits) {
    cord_write_packet(50, JSON({"e":"dock-ir","bits":%d}), (int) bits);
}
