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

// Jumeau numérique (phase 5.5) — monde virtuel host.
// Chaque sim_tick() avance la physique de 1 ms et met à jour les registres
// stubs (PORTx) lus par le vrai firmware : encodeurs quadrature (RD8/RD9,
// RD11/RD10), bumper (RG9/RG15, actifs LOW), capteurs de chute (RB8/RB10/RB11,
// actifs HIGH — jamais déclenchés ici), roues levées (RD6/RD7, actifs LOW),
// récepteurs IR de la base (RA14/RA15, actifs LOW) et détecteur de base
// (RB1, actif HIGH). L'entrée IR télécommande (RB12) est laissée au script.

#include "sim.h"
#include "params.h"
#include "xc.h"
#include "cordlib/cord_motors.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SIM_IR_RANGE 3.0f   // m, portée des récepteurs IR de la base
#define SIM_DOCK_RADIUS 0.18f // m, distance considérée "sur la base"

float sim_x, sim_y, sim_theta;
uint_fast32_t sim_time_ms;

static float wheel_vl, wheel_vr;      // vitesses roues signées (m/s)
static float acc_l, acc_r;          // accumulateurs d'encodeur (ticks)
static uint8_t phase_l, phase_r;      // état quadrature 0..3

static float wrap_angle(float a) {
    while (a > (float)M_PI)
        a -= (float)(2.0 * M_PI);
    while (a < (float)-M_PI)
        a += (float)(2.0 * M_PI);
    return a;
}

void sim_cb_motor(cord_motor_type motor, float throttle) {
    if (motor == WHEEL_LEFT)
        wheel_vl = throttle * SIM_WHEEL_VMAX;
    else if (motor == WHEEL_RIGHT)
        wheel_vr = throttle * SIM_WHEEL_VMAX;
}

float sim_cb_battery_status(void) {
    return 0.9f; // batterie constante : le homing est piloté par la télécommande
}

uint_fast32_t sim_cb_time_ms(void) {
    return sim_time_ms;
}

float sim_cb_time(void) {
    return sim_time_ms * 0.001f;
}

// Séquence quadrature "avant" (cf. QUAD_TABLE dans wheels.c) :
// 00 -> 10 -> 11 -> 01 -> 00, chaque transition vaut +1 tick.
static void set_quad(uint8_t phase, bool *a, bool *b) {
    *a = (phase == 1 || phase == 2);
    *b = (phase == 2 || phase == 3);
}

void sim_world_reset(void) {
    sim_x = SIM_DOCK_X;
    sim_y = SIM_DOCK_Y;
    sim_theta = 0;
    sim_time_ms = 0;
    wheel_vl = wheel_vr = 0;
    acc_l = acc_r = 0;
    phase_l = phase_r = 0;
    // encodeurs au repos (00)
    PORTDbits.RD8 = 0; PORTDbits.RD9 = 0;
    PORTDbits.RD11 = 0; PORTDbits.RD10 = 0;
    // bumper relâché (actif LOW), pas de chute (actif HIGH), roues posées (actif LOW)
    PORTGbits.RG9 = 1; PORTGbits.RG15 = 1;
    PORTBbits.RB8 = 0; PORTBbits.RB10 = 0; PORTBbits.RB11 = 0;
    PORTDbits.RD6 = 1; PORTDbits.RD7 = 1;
    // hors de la base : IR dock inactifs (actif LOW), pas d'adaptateur (actif HIGH)
    PORTAbits.RA14 = 1; PORTAbits.RA15 = 1;
    PORTBbits.RB1 = 0;
    PORTBbits.RB12 = 0; // récepteur IR télécommande inactif
}

static void drive_encoders(void) {
    float meters_per_tick = (float)(2.0 * M_PI * WHEEL_RADIUS) / WHEEL_ENCODER_TICKS_PER_REV;
    acc_l += wheel_vl * 0.001f / meters_per_tick;
    while (acc_l >= 1.0f) { acc_l -= 1.0f; phase_l = (uint8_t)((phase_l + 1) & 3); }
    while (acc_l <= -1.0f) { acc_l += 1.0f; phase_l = (uint8_t)((phase_l + 3) & 3); }
    acc_r += wheel_vr * 0.001f / meters_per_tick;
    while (acc_r >= 1.0f) { acc_r -= 1.0f; phase_r = (uint8_t)((phase_r + 1) & 3); }
    while (acc_r <= -1.0f) { acc_r += 1.0f; phase_r = (uint8_t)((phase_r + 3) & 3); }
    {
        bool a, b;
        set_quad(phase_l, &a, &b);
        PORTDbits.RD8 = a; PORTDbits.RD9 = b;
        set_quad(phase_r, &a, &b);
        PORTDbits.RD11 = a; PORTDbits.RD10 = b;
    }
}

void sim_tick(void) {
    float vl = wheel_vl, vr = wheel_vr;
    float d = (vl + vr) * 0.0005f;      // (vl+vr)/2 * 1 ms
    float dth = (vr - vl) / WHEEL_GAP * 0.001f;
    float mid = sim_theta + dth / 2.0f;
    float nx = sim_x + d * cosf(mid);
    float ny = sim_y + d * sinf(mid);
    float dx, dy, dist, ang;

    // collisions avec les murs : on bloque et on presse le bumper
    PORTGbits.RG9 = 1;
    PORTGbits.RG15 = 1;
    if (nx < SIM_ROBOT_R)     { nx = SIM_ROBOT_R;     PORTGbits.RG9 = 0; PORTGbits.RG15 = 0; }
    if (nx > SIM_ROOM_W - SIM_ROBOT_R) { nx = SIM_ROOM_W - SIM_ROBOT_R; PORTGbits.RG9 = 0; PORTGbits.RG15 = 0; }
    if (ny < SIM_ROBOT_R)     { ny = SIM_ROBOT_R;     PORTGbits.RG9 = 0; PORTGbits.RG15 = 0; }
    if (ny > SIM_ROOM_H - SIM_ROBOT_R) { ny = SIM_ROOM_H - SIM_ROBOT_R; PORTGbits.RG9 = 0; PORTGbits.RG15 = 0; }
    sim_x = nx;
    sim_y = ny;
    sim_theta = wrap_angle(sim_theta + dth);

    drive_encoders();

    // récepteurs IR de la base (actifs LOW) : comme le vrai dock, la base est
    // vue à gauche (RA14) ou à droite (RA15) selon le décalage angulaire, les
    // deux quand on est bien en face. + détecteur d'adaptateur (RB1).
    dx = SIM_DOCK_X - sim_x;
    dy = SIM_DOCK_Y - sim_y;
    dist = sqrtf(dx * dx + dy * dy);
    ang = wrap_angle(atan2f(dy, dx) - sim_theta);
    if (dist < SIM_IR_RANGE) {
        if (ang > 0.15f)       { PORTAbits.RA14 = 0; PORTAbits.RA15 = 1; }
        else if (ang < -0.15f) { PORTAbits.RA14 = 1; PORTAbits.RA15 = 0; }
        else                   { PORTAbits.RA14 = 0; PORTAbits.RA15 = 0; }
    } else {
        PORTAbits.RA14 = 1;
        PORTAbits.RA15 = 1;
    }
    PORTBbits.RB1 = dist < SIM_DOCK_RADIUS ? 1 : 0;
}
