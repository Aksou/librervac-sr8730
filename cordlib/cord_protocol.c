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

#include "cord_connection.h"
#include "../jsmn/jsmn.h" // TODO required but not included in the source
#include "cord_sound.h"
#include "cord_wheels.h"
#include "cord_motors.h"
#include "cord_hw.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>

#ifndef __SDCC
#define PROTOCOL_BUFFER_SIZE 200
#define PROTOCOL_TOKENS 30
#else
#define PROTOCOL_BUFFER_SIZE 100
#define PROTOCOL_TOKENS 20
#define MAX_PACKET_SIZE 150
#endif
//#define VOID_BYTE       0x00

// TODO we can get rid of this buffer to save some space
// + 1 for extra null byte
char buf[PROTOCOL_BUFFER_SIZE + 1]; // max packet size // TODO increase it?
size_t buf_size;

// Sanity checks on the protocol buffers (C11 static assertions).
_Static_assert(PROTOCOL_BUFFER_SIZE > 0, "PROTOCOL_BUFFER_SIZE must be positive");
_Static_assert(PROTOCOL_TOKENS > 0 && PROTOCOL_TOKENS <= PROTOCOL_BUFFER_SIZE,
        "each jsmn token needs at least one input byte");
_Static_assert(sizeof(buf) == PROTOCOL_BUFFER_SIZE + 1,
        "buf must hold PROTOCOL_BUFFER_SIZE bytes plus the null terminator");

// We will be using these global vars. Makes life easier.
jsmn_parser parser;
jsmntok_t tokens[PROTOCOL_TOKENS]; // Also specifies the max amount of tokens
int token_count;

static inline bool eq(size_t index, const char *str) {
    return strncmp(str, buf + tokens[index].start,
            tokens[index].end - tokens[index].start) == 0;
}

// Minimal decimal parser (no atof): the target is built with -mno-float,
// so we avoid pulling the libc soft-float conversion routines into the
// protocol hot path. Handles an optional sign, integer and fraction parts.
static float parse_float(const char *s) {
    float value = 0;
    float frac = 0.1f;
    int sign = 1;
    while (*s == ' ' || *s == '\t')
        s++;
    if (*s == '-') {
        sign = -1;
        s++;
    } else if (*s == '+')
        s++;
    while (*s >= '0' && *s <= '9') {
        value = value * 10 + (*s - '0');
        s++;
    }
    if (*s == '.') {
        s++;
        while (*s >= '0' && *s <= '9') {
            value += (*s - '0') * frac;
            frac *= 0.1f;
            s++;
        }
    }
    return sign * value;
}

// TODO is there any way to parse it in one pass?

// TODO we can optimize things greatly if we check just the
// first character (but not all clients are going to send ordered hashes)
// TODO or perhaps we should consider other protocol (i.e. non plaintext)

static void process_beep() {
    float pitch    = 0;
    float duration = 0;
    float volume   = 0;
    size_t skip_to = 0;
    size_t i;
    for (i = 1; i < token_count; i++) { // TODO increment by two?
        if (tokens[i].start < skip_to)
            continue;
        if (tokens[i].type == JSMN_OBJECT || tokens[i].type == JSMN_ARRAY) {
            skip_to = tokens[i].end;
        } else if (tokens[i].type == JSMN_STRING && i + 1 < token_count) {
            if      (eq(i, "pitch"   ))
                pitch    = parse_float(buf + tokens[i + 1].start);
            else if (eq(i, "duration"))
                duration = parse_float(buf + tokens[i + 1].start);
            else if (eq(i, "volume"  ))
                volume   = parse_float(buf + tokens[i + 1].start);
        }
        // we will just skip JSMN_PRIMITIVE and possibly something else
    }
    cord_buzzer_queue_beep(pitch, duration, volume);
}

static void process_motor() {
    bool ok = false;
    cord_motor_type motor;
    float throttle = 0;
    size_t skip_to = 0;
    size_t i;
    for (i = 1; i < token_count; i++) { // TODO increment by two?
        if (tokens[i].start < skip_to)
            continue;
        //if (tokens[i].type == JSMN_OBJECT || tokens[i].type == JSMN_ARRAY) {
        if (tokens[i].type == JSMN_STRING && i + 1 < token_count) {
            skip_to = tokens[i + 1].end;
            if (eq(i, "motor")) {
                char *str = buf + tokens[i + 1].start;
                int len = tokens[i + 1].end - tokens[i + 1].start;
                ok = true;
                if      (strncmp("wheel left",  str, len) == 0)
                    motor = WHEEL_LEFT;
                else if (strncmp("wheel right", str, len) == 0)
                    motor = WHEEL_RIGHT;
                else if (strncmp("brush main",  str, len) == 0) {
                    motor = BRUSH_MAIN;
                } else if (strncmp("brush sides", str, len) == 0)
                    motor = BRUSH_SIDES;
                else if (strncmp("brush left",  str, len) == 0)
                    motor = BRUSH_LEFT;
                else if (strncmp("brush right", str, len) == 0)
                    motor = BRUSH_RIGHT;
                else if (strncmp("vacuum",      str, len) == 0)
                    motor = VACUUM;
                else
                    ok = false;
            } else if (eq(i, "throttle"))
                throttle = parse_float(buf + tokens[i + 1].start);
        }
        // we will just skip JSMN_PRIMITIVE and possibly something else
    }
    if (ok) // TODO handle broken packets
        cord_set_motor_throttle(motor, throttle);
}

static void process_move() {
    float length = 0;
    float radius = 0;
    size_t skip_to = 0;
    size_t i;
    for (i = 1; i < token_count; i++) {
        if (tokens[i].start < skip_to)
            continue;
        if (tokens[i].type == JSMN_STRING && i + 1 < token_count) {
            skip_to = tokens[i + 1].end;
            if (eq(i, "length")) {
                length = parse_float(buf + tokens[i + 1].start);
            } else if (eq(i, "radius"))
                radius = parse_float(buf + tokens[i + 1].start);
        }
        // we will just skip JSMN_PRIMITIVE and possibly something else
    }
    if (length != 0 && radius != 0) // TODO handle broken packets
        cord_move_arc(length, radius);
    else if (length != 0)
        cord_move(length);
}

// Diagnostic hardware : {"c":"mux","n":3} -> sélectionne le canal IR N
static void process_mux() {
    float n = -1;
    size_t skip_to = 0;
    size_t i;
    for (i = 1; i < token_count; i++) {
        if (tokens[i].start < skip_to)
            continue;
        if (tokens[i].type == JSMN_STRING && i + 1 < token_count) {
            skip_to = tokens[i + 1].end;
            if (eq(i, "n"))
                n = parse_float(buf + tokens[i + 1].start);
        }
    }
    if (n >= 0)
        hw_mux_select((int) n);
}

static void process_command(const char *str, size_t length) {
    if (strncmp("motor", str, length) == 0)
        process_motor();
    else if (strncmp("move", str, length) == 0)
        process_move();
    else if (strncmp("beep", str, length) == 0)
        process_beep();
    else if (strncmp("position", str, length) == 0)
        hw_report_position(); // Phase 2: odometry pose
    else if (strncmp("clean", str, length) == 0)
        hw_start_clean();  // Phase 3.3: coverage strategy
    else if (strncmp("dock", str, length) == 0)
        hw_start_dock();   // Phase 3.4: homing
    else if (strncmp("stop", str, length) == 0)
        hw_stop_all();     // Phase 3.5: back to MODE_IDLE
    else if (strncmp("pause", str, length) == 0)
        hw_stop_all();     // pause == stop for now
    else if (strncmp("map", str, length) == 0)
        hw_report_map();   // Phase 4a: carte de session (map-begin/chunk/end)
    else if (strncmp("pins", str, length) == 0)
        hw_report_pins();  // diagnostic hardware (diag.c)
    else if (strncmp("mux", str, length) == 0)
        process_mux();     // diagnostic : sélection canal IR IC_SENSORS
}

#include "cord_hw.h"
#include "cord_protocol.h"

// TODO make it bulletproof

static void process_packet() {
    size_t skip_to = 0;
    size_t i;
    jsmn_init(&parser);
    token_count = jsmn_parse(&parser, buf, buf_size, tokens, PROTOCOL_TOKENS);
    /*char buffer[40];
    sprintf(buffer, "Token count = %d\r\nJSON:", token_count);
    for (int i = 0; i < 100; i++) {
        if (buffer[i] == 0)
            break;
        cord_connection_output_put(buffer[i]);
    }
    //for (int i = 0; i < buf_size; i++) {
    //    cord_connection_output_put(buf[i]);
    //}
    cord_connection_output_put('\r');
    cord_connection_output_put('\n');
     */
    if (token_count < 0)
        return; // TODO handle corrupt data gracefully

    // TODO make use of non-strict mode, allow some sloppiness
    if (token_count < 1 || tokens[0].type != JSMN_OBJECT) // should be surrounded by {}
        return; // TODO handle weird packets gracefully

    for (i = 1; i < token_count; i++) {
        if (tokens[i].start < skip_to)
            continue;
        //if (tokens[i].type == JSMN_OBJECT || tokens[i].type == JSMN_ARRAY) {
        if (tokens[i].type == JSMN_STRING) {
            if (i + 1 < token_count) {
                if (eq(i, "c") && i + 1 < token_count) {
                    process_command(&buf[tokens[i + 1].start], tokens[i + 1].end - tokens[i + 1].start);
                    return;
                }
                skip_to = tokens[i + 1].end;
            }
        } else
            return; // TODO parsing error
    }
}

void cord_protocol_process_input() {
    char byte;
    // TODO should it loop until we have nothing to process?
    if (cord_connection_input_size() <= 0)
        return; // nothing to do here
    byte = cord_connection_input_pull();
    if (byte == SEP) {
        if (buf_size > 0)
            process_packet();
        buf_size = 0;
        return;
    }
    if (buf_size >= PROTOCOL_BUFFER_SIZE)
        return; // TODO handle overflow gracefully
    buf[buf_size++] = byte;
}

#ifdef __SDCC
// error 2: Initializer element is not constant
// Also has to be outside of a function, otherwise we are polluting the stack
char packet_buf[MAX_PACKET_SIZE];
#endif

void cord_write_packet(size_t max_packet_size, const char *format, ...) {
#ifndef __SDCC
    char packet_buf[max_packet_size];
#endif
    va_list args;
    int packet_length;
    int i;
    va_start(args, format);
#ifdef __SDCC
    // TODO vsnprintf should be supported with --std-c11
    packet_length = vsprintf(packet_buf, format, args);
#else
    packet_length = vsnprintf(packet_buf, max_packet_size, format, args);
#endif
    va_end(args);

    if (packet_length < 0 || packet_length >= max_packet_size)
        return; // TODO is there any better way to handle it?

    hw_toggle_interrupts(false);
    for (i = 0; i < packet_length; i++)
        cord_connection_output_put(packet_buf[i]);
    cord_connection_output_put(SEP);
    hw_toggle_interrupts(true);
}
