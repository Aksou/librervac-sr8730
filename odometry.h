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

// Odometry (2.2): differential-drive pose integration from the wheel
// encoder ticks (cordlib). Pose is relative to the pose at the last
// odometry_reset() — x/y in meters, theta in radians.

void odometry_step();
void odometry_reset();

float odometry_get_x();
float odometry_get_y();
float odometry_get_theta();

// Emits {"c":"position","x":..,"y":..,"theta":..} over CORD
void odometry_report();
