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

// IMU (2.6): CruizCore R1050K gyroscope. Only the power supply is wired
// for now; the UART link (pins + baud, ASCII "CruizCore R1K" frames) has
// to be identified on the physical robot — see docs/audit-hardware.md.

#include "imu.h"
#include "gpio.h"

static float yaw_rate;

void setup_imu() {
    CONFIGURE_PIN(PIN_ACCELGYRO_POWER, OUTPUT);
    DIGPIN(PIN_ACCELGYRO_POWER, on); // active LOW: on = powered
}

void imu_step() {
    // TODO read yaw rate from the R1050K UART frames
}

float imu_get_yaw_rate() {
    return yaw_rate;
}
