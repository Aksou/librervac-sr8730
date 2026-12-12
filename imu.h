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

// IMU (2.6): gyroscope CruizCore R1050K (confirmé au démontage,
// docs/audit-hardware.md). Alimentation sur PIN_ACCELGYRO_POWER (PF7,
// active LOW). Liaison UART série — broches RX/TX et baud restant à
// identifier sur le hardware (trames ASCII "CruizCore R1K").

void setup_imu();
void imu_step();

// Yaw rate in rad/s, 0 until the UART driver is written (2.6).
// Sera fusionné dans l'odométrie pour borner la dérive angulaire.
float imu_get_yaw_rate();
