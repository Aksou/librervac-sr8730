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
#include <stdint.h>
#include "cordlib/cord_motors.h"

// Jumeau numérique (phase 5.5) — host uniquement, jamais embarqué dans le
// firmware (le Makefile ne compile en cible que les *.c de la racine).
// Monde virtuel : pièce rectangulaire avec base IR ; le robot différentiel
// est piloté en boucle fermée avec le VRAI firmware (main.c + cordlib) via
// les registres stubs : encodeurs quadrature, bumper, IR dock, détecteur de
// base, récepteur IR télécommande.

#define SIM_ROOM_W 5.0f   // m
#define SIM_ROOM_H 4.0f   // m
#define SIM_DOCK_X 0.3f   // base dans le coin bas-gauche, orientée +x
#define SIM_DOCK_Y 0.3f
#define SIM_ROBOT_R 0.17f // rayon pour les collisions murs
#define SIM_WHEEL_VMAX 0.35f // vitesse roue (m/s) à throttle 1.0

extern float sim_x, sim_y, sim_theta;
extern uint_fast32_t sim_time_ms;

void sim_world_reset(void);
void sim_tick(void); // avance le monde de 1 ms virtuelle (physique + pins)

// Callbacks branchés après firmware_main() pour remplacer le hardware
void sim_cb_motor(cord_motor_type motor, float throttle);
float sim_cb_battery_status(void);
uint_fast32_t sim_cb_time_ms(void);
float sim_cb_time(void);
