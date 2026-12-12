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

#include <stdbool.h>

// Phase 3 — navigation intelligente.
// navigation_step() is called from the main step() loop; it runs the
// closed-loop trajectory controller (3.1), the safety reactions (3.2),
// the coverage strategy (3.3) and the IR-dock homing (3.4), and watches
// the battery level to trigger homing (3.4).

typedef enum {
    NAV_IDLE,   ///< no closed-loop motion in progress
    NAV_MOVE,   ///< closed-loop move/turn/arc towards an odometry target
    NAV_COVER,  ///< coverage strategy (spiral then boustrophedon, 3.3)
    NAV_RECOVER,///< back-up + turn after a bump while WORKING (3.3)
    NAV_DOCK    ///< homing towards the dock (3.4)
} nav_state;

void navigation_step();
nav_state nav_get_state();
bool nav_is_busy();

// High-level entry points, registered in main.c as CORD move callbacks
// (cord_wheels_set_move_callbacks) and command callbacks (hw_start_clean /
// hw_start_dock / hw_stop_all).
void nav_move(float length);                 // m, signe = direction
void nav_move_arc(float length, float radius); // arc: angle = length/radius
void nav_turn(float angle);                  // rad, + = left
void nav_start_clean();                      // 3.3 coverage + MODE_WORKING
void nav_start_dock();                       // 3.4 homing + MODE_DOCKING
void nav_stop_all();                         // back to MODE_IDLE
