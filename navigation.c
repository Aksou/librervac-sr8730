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

// Phase 3 — navigation intelligente.
//
// 3.1 Closed-loop moves: nav_move/nav_turn/nav_move_arc set an odometry
//     target (relative distance + relative heading) and a P controller
//     updates the linear/angular speed goals of cordlib every step.
//     {"e":"move-finished"} is emitted when the target is reached,
//     {"e":"move-aborted","reason":...} on safety/timeout.
// 3.2 Safety: bumper (soft) and cliff/wheel-lift (hard) abort the current
//     move; while WORKING a bump triggers a RECOVER (back up, turn, resume).
// 3.3 Coverage: spiral (growing square) then boustrophedon (straight
//     lines with alternating 180° turns) while MODE_WORKING.
// 3.4 Homing: rotate until a dock IR receiver fires, then approach with
//     lateral correction from the left/right IR bits; triggered by the
//     "dock" command or automatically when the battery is low.
// 3.5 Modes are driven through cord_set_mode() (see cord_cordlib.c).

#include "navigation.h"
#include "params.h"
#include "odometry.h"
#include "map.h"
#include "sensors.h"
#include "bumper.h"
#include "cordlib/cord_wheels.h"
#include "cordlib/cord_motors.h"
#include "cordlib/cord_hw.h"
#include "cordlib/cord_cordlib.h"
#include "cordlib/cord_protocol.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static nav_state state = NAV_IDLE;

// Odometry target of the current NAV_MOVE (relative to the start pose)
static float start_x, start_y, start_theta;
static float target_dist;   // m, signed
static float target_ang;    // rad, signed

// Sequence bookkeeping (coverage / recover): a move or turn launched by
// the strategy itself, whose completion triggers the next action.
static bool seq_waiting;

// Coverage strategy (3.3)
static int cover_idx;
static bool cover_phase_turn;
static bool cover_turn_left;

// Recover maneuver (3.3): >= 0 while backing away after a bump, -1 otherwise
static int recover_phase = -1;
static bool recovering; // true while the back-up maneuver is in progress

static void cover_advance();
static void cover_or_recover_next();

// Docking (3.4): 0 = search (rotate), 1 = approach
static int dock_phase;
static uint_fast32_t dock_start_ms;

static float wrap_angle(float a) {
    while (a > (float)M_PI)
        a -= (float)(2.0 * M_PI);
    while (a < (float)-M_PI)
        a += (float)(2.0 * M_PI);
    return a;
}

static float clampf(float v, float limit) {
    if (v > limit)
        return limit;
    if (v < -limit)
        return -limit;
    return v;
}

nav_state nav_get_state() {
    return state;
}

bool nav_is_busy() {
    return state != NAV_IDLE;
}

static void emit_move_finished() {
    cord_write_packet(60, JSON({"e":"move-finished"}));
}

static void emit_move_aborted(const char *reason) {
    cord_write_packet(60, JSON({"e":"move-aborted","reason":"%s"}), reason);
}

static void begin_move(float dist, float ang) {
    start_x = odometry_get_x();
    start_y = odometry_get_y();
    start_theta = odometry_get_theta();
    target_dist = dist;
    target_ang = ang;
    state = NAV_MOVE;
}

void nav_move(float length) {
    seq_waiting = false;
    begin_move(length, 0);
}

void nav_turn(float angle) {
    seq_waiting = false;
    begin_move(0, angle);
}

void nav_move_arc(float length, float radius) {
    float ang = (radius != 0) ? length / radius : 0;
    seq_waiting = false;
    begin_move(length, ang);
}

static void finish_move() {
    cord_stop_moving();
    state = NAV_IDLE;
    emit_move_finished();
    if (seq_waiting) {
        seq_waiting = false;
        cover_or_recover_next();
    }
}

static void abort_move(const char *reason) {
    cord_stop_moving();
    state = NAV_IDLE;
    seq_waiting = false;
    emit_move_aborted(reason);
}

// --- 3.3 coverage sequence -------------------------------------------------

static void cover_or_recover_next() {
    if (recover_phase >= 0) {
        // RECOVER: back up, then resume coverage
        if (recover_phase == 0) {
            recover_phase = 1;
            seq_waiting = true;
            begin_move(-NAV_RECOVER_BACK, 0);
        } else {
            recover_phase = -1;
            recovering = false;
            state = NAV_COVER;
            cover_advance();
        }
        return;
    }
    cover_advance();
}

static void cover_advance() {
    if (!cover_phase_turn) {
        float d;
        if (cover_idx < NAV_COVER_SPIRAL_STEPS)
            d = NAV_COVER_SPIRAL_FIRST + NAV_COVER_SPIRAL_STEP * cover_idx;
        else
            d = NAV_COVER_LINE;
        // 4a.4: raccourcir le segment à la prochaine cellule déjà nettoyée
        // (0 = segment entier déjà couvert, le move nul finit immédiatement)
        d = map_dist_to_cleaned(d);
        if (d < MAP_CELL_SIZE)
            d = 0;
        cover_phase_turn = true;
        seq_waiting = true;
        begin_move(d, 0);
    } else {
        float a;
        if (cover_idx < NAV_COVER_SPIRAL_STEPS) {
            a = (float)M_PI / 2.0f; // spiral: always +90°
        } else {
            // boustrophedon: alternating 180° so the robot snakes
            a = cover_turn_left ? (float)M_PI : (float)-M_PI;
            cover_turn_left = !cover_turn_left;
        }
        cover_phase_turn = false;
        cover_idx++;
        seq_waiting = true;
        begin_move(0, a);
    }
}

// --- 3.3/3.5 high-level entries --------------------------------------------

static void cleaning_motors(bool on) {
    cord_set_motor_throttle(VACUUM, on ? 1.0f : 0.0f);
    cord_set_motor_throttle(BRUSH_MAIN, on ? 1.0f : 0.0f);
    cord_set_motor_throttle(BRUSH_SIDES, on ? 1.0f : 0.0f);
}

void nav_start_clean() {
    cord_set_mode(MODE_WORKING);
    cleaning_motors(true);
    map_reset(); // 4a: nouvelle carte de session à chaque nettoyage
    cover_idx = 0;
    cover_phase_turn = false;
    cover_turn_left = true;
    recover_phase = -1;
    state = NAV_COVER;
    cover_advance();
}

void nav_stop_all() {
    cord_stop_moving();
    cleaning_motors(false);
    state = NAV_IDLE;
    seq_waiting = false;
    recover_phase = -1;
    recovering = false;
    cord_set_mode(MODE_IDLE);
}

// --- 3.4 homing ------------------------------------------------------------

void nav_start_dock() {
    if (hw_is_docked()) {
        cord_write_packet(50, JSON({"e":"docked"}));
        cord_set_mode(MODE_IDLE);
        return;
    }
    cord_set_mode(MODE_DOCKING);
    cleaning_motors(false);
    dock_phase = 0;
    dock_start_ms = hw_get_time_ms();
    state = NAV_DOCK;
}

static void dock_step() {
    uint8_t bits;
    if (hw_is_docked()) {
        cord_stop_moving();
        state = NAV_IDLE;
        cord_set_mode(MODE_IDLE);
        cord_write_packet(50, JSON({"e":"docked"}));
        return;
    }
    if (hw_get_time_ms() - dock_start_ms > NAV_DOCK_TIMEOUT_MS) {
        abort_move("dock-timeout");
        cord_set_mode(MODE_IDLE);
        return;
    }
    bits = dock_ir_get();
    if (dock_phase == 0) {
        if (bits == 0) {
            // no IR beacon in sight: rotate slowly until one fires
            cord_set_speed_goal(0);
            cord_set_turn_goal(NAV_DOCK_SEARCH_W);
        } else {
            dock_phase = 1;
        }
    }
    if (dock_phase == 1) {
        // approach with lateral correction from the left/right receivers.
        // Sign convention to calibrate on hardware (docs/calibration.md).
        float w = 0;
        if ((bits & 0x01) && !(bits & 0x02))
            w = 0.4f;  // beacon seen left  -> steer left
        else if ((bits & 0x02) && !(bits & 0x01))
            w = -0.4f; // beacon seen right -> steer right
        cord_set_speed_goal(NAV_DOCK_SPEED);
        cord_set_turn_goal(w);
    }
}

// --- main per-step controller ----------------------------------------------

static void move_step() {
    float dx = odometry_get_x() - start_x;
    float dy = odometry_get_y() - start_y;
    // signed distance travelled along the initial heading
    float dist = dx * cosf(start_theta) + dy * sinf(start_theta);
    float err_dist = target_dist - dist;
    float err_ang = wrap_angle(start_theta + target_ang - odometry_get_theta());
    float v, w;
    if (fabsf(err_dist) < NAV_EPS_DIST && fabsf(err_ang) < NAV_EPS_ANG) {
        finish_move();
        return;
    }
    v = clampf(NAV_KP_LIN * err_dist, NAV_VMAX);
    w = clampf(NAV_KP_ANG * err_ang, NAV_WMAX);
    cord_set_speed_goal(v);
    cord_set_turn_goal(w);
}

void navigation_step() {
    bool hard_safety = sensors_safety_active();
    bool soft_safety = bumper_any_pressed();

    // 3.2: hard safety (cliff, wheel lift) always aborts immediately;
    // a bump aborts too, except while RECOVERing (we are backing away
    // from the obstacle on purpose).
    if (state != NAV_IDLE && (hard_safety || (soft_safety && !recovering))) {
        abort_move(hard_safety ? "cliff-or-lift" : "bumper");
        if (cord_mode == MODE_WORKING) {
            if (!hard_safety)
                map_mark_obstacle_world(odometry_get_x(), odometry_get_y());
            recover_phase = 0;
            recovering = true;
            state = NAV_RECOVER;
            cover_or_recover_next();
        }
        return;
    }

    // 3.4: low battery while cleaning -> automatic homing
    if (cord_mode == MODE_WORKING && state != NAV_DOCK
            && hw_get_battery_status() < NAV_BATTERY_LOW) {
        nav_start_dock();
        return;
    }

    switch (state) {
        case NAV_MOVE:
            move_step();
            break;
        case NAV_COVER:
        case NAV_RECOVER:
            // sequenced actions run as NAV_MOVE internally; nothing to do
            // here until the current move finishes (see finish_move)
            if (state == NAV_COVER && !seq_waiting)
                cover_advance();
            break;
        case NAV_DOCK:
            dock_step();
            break;
        case NAV_IDLE:
        default:
            break;
    }
}
