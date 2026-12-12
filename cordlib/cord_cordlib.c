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

#include "cord_cordlib.h"
#include "cord_wheels.h"
#include "cord_protocol.h"

cord_working_mode cord_mode = MODE_IDLE;

const char* cord_mode_name(cord_working_mode mode) {
    switch (mode) {
        case MODE_BOOTING:  return "booting";
        case MODE_IDLE:     return "idle";
        case MODE_WORKING:  return "working";
        case MODE_SLEEPING: return "sleeping";
        case MODE_DOCKING:  return "docking";
    }
    return "unknown";
}

void cord_set_mode(cord_working_mode mode) {
    if (mode == cord_mode)
        return;
    // Leaving an active mode always stops the wheels first (Phase 3.5).
    if ((cord_mode == MODE_WORKING || cord_mode == MODE_DOCKING)
            && (mode == MODE_IDLE || mode == MODE_SLEEPING || mode == MODE_BOOTING))
        cord_stop_moving();
    cord_mode = mode;
    cord_write_packet(50, JSON({"e":"mode","mode":"%s"}), cord_mode_name(mode));
}
