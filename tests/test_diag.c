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

// Host unit tests for diag.c (mode diagnostic hardware) : dump des pins sur
// CORD et sélection du multiplexeur IR IC_SENSORS.

#include "test_framework.h"

#include <string.h>
#include "xc.h"
#include "../diag.h"
#include "../cordlib/cord_hw.h"
#include "../cordlib/cord_connection.h"
#include "../cordlib/cord_protocol.h"

static uint_fast32_t sim_time_ms;

static uint_fast32_t cb_get_time_ms(void) {
    return sim_time_ms;
}

static void cb_toggle_interrupts(bool enable) {
    (void) enable;
}

static void reset_all(void) {
    sim_time_ms = 1000;
    // pins par défaut : tout inactif (niveaux bruts à 1 pour les actifs LOW)
    PORTDbits.RD6 = 1; PORTDbits.RD7 = 1; PORTDbits.RD8 = 0; PORTDbits.RD9 = 0;
    PORTDbits.RD10 = 0; PORTDbits.RD11 = 0;
    PORTBbits.RB8 = 0; PORTBbits.RB10 = 0; PORTBbits.RB11 = 0;
    PORTBbits.RB1 = 0; PORTBbits.RB12 = 0;
    PORTAbits.RA10 = 0; PORTAbits.RA14 = 1; PORTAbits.RA15 = 1;
    PORTFbits.RF6 = 1; PORTEbits.RE8 = 1; PORTGbits.RG8 = 0;
    PORTGbits.RG9 = 1; PORTGbits.RG15 = 1;
    while (cord_connection_output_size() > 0)
        cord_connection_output_pull();
}

static size_t drain_output(char *out, size_t cap) {
    size_t n = 0;
    while (cord_connection_output_size() > 0 && n + 1 < cap)
        out[n++] = (char) cord_connection_output_pull();
    out[n] = 0;
    return n;
}

static void feed_command(const char *cmd) {
    size_t i;
    for (i = 0; cmd[i] != 0; i++) {
        cord_connection_input_put((uint_fast8_t) cmd[i]);
        cord_protocol_process_input();
    }
    cord_connection_input_put(SEP);
    cord_protocol_process_input();
}

static void run_tests(void) {
    char out[512];

    set_callback_get_time_ms(&cb_get_time_ms);
    set_callback_toggle_interrupts(&cb_toggle_interrupts);
    set_callback_report_pins(&diag_report_pins);
    set_callback_mux_select(&diag_mux_select);

    // diag_report_pins reflète les niveaux des broches
    reset_all();
    PORTDbits.RD8 = 1;        // encodeur gauche voie 1
    PORTAbits.RA14 = 0;       // IR dock gauche actif (actif LOW)
    PORTBbits.RB11 = 1;        // capteur de chute gauche actif (actif HIGH)
    diag_report_pins();
    CHECK(drain_output(out, sizeof(out)) > 0);
    CHECK(strstr(out, "\"e\":\"pins\"") != NULL);
    CHECK(strstr(out, "\"encL1\":1") != NULL);
    CHECK(strstr(out, "\"encL2\":0") != NULL);
    CHECK(strstr(out, "\"cliffL\":1") != NULL);
    CHECK(strstr(out, "\"e\":\"sensors\"") != NULL); // 2e paquet
    CHECK(strstr(out, "\"dockL\":1") != NULL);
    CHECK(strstr(out, "\"adapter\":0") != NULL);

    // diag_mux_select : canal 3 = 0b011 -> A=1, B=1, C=0 (D15, D14, B15)
    reset_all();
    diag_mux_select(3);
    CHECK_EQ_INT(LATDbits.LATD15, 1);
    CHECK_EQ_INT(LATDbits.LATD14, 1);
    CHECK_EQ_INT(LATBbits.LATB15, 0);
    CHECK(drain_output(out, sizeof(out)) > 0);
    CHECK(strstr(out, "\"e\":\"mux\"") != NULL);
    CHECK(strstr(out, "\"n\":3") != NULL);
    CHECK(strstr(out, "\"x\":0") != NULL);

    // canal invalide -> rien
    reset_all();
    diag_mux_select(9);
    CHECK(drain_output(out, sizeof(out)) == 0);

    // commandes CORD de bout en bout : {"c":"pins"} et {"c":"mux","n":5}
    reset_all();
    feed_command("{\"c\":\"pins\"}");
    CHECK(drain_output(out, sizeof(out)) > 0);
    CHECK(strstr(out, "\"e\":\"pins\"") != NULL);

    reset_all();
    feed_command("{\"c\":\"mux\",\"n\":5}");
    CHECK_EQ_INT(LATDbits.LATD15, 1); // canal 5 = 0b101 -> A=1 B=0 C=1
    CHECK_EQ_INT(LATDbits.LATD14, 0);
    CHECK_EQ_INT(LATBbits.LATB15, 1);
    CHECK(drain_output(out, sizeof(out)) > 0);
    CHECK(strstr(out, "\"n\":5") != NULL);
}

TEST_MAIN()
