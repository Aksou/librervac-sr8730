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

// Mode diagnostic (banc de test hardware, docs/audit-hardware.md) : dump des
// états de broches sur CORD pour guider les vérifications au port "USB"
// (UART CORD) sans multimètre. Les encodeurs ont un niveau actif inconnu
// ("?" dans pinout.h) -> on rapporte leur état brut.

#include "diag.h"
#include "pinout.h"
#include "multiplexer.h"
#include "cordlib/cord_protocol.h"
#include <stdbool.h>

void diag_report_pins(void) {
    // Deux paquets pour tenir dans PROTOCOL_BUFFER_SIZE (200) :
    // 1) encodeurs + sécurité (chute / roues levées)
    cord_write_packet(160, JSON({"e":"pins"
        ,"encL1":%d,"encL2":%d,"encR1":%d,"encR2":%d
        ,"cliffL":%d,"cliffM":%d,"cliffR":%d
        ,"liftL":%d,"liftR":%d}),
        READPIN_RAW(PIN_WHEEL_LEFT_ENCODER_1) ? 1 : 0,
        READPIN_RAW(PIN_WHEEL_LEFT_ENCODER_2) ? 1 : 0,
        READPIN_RAW(PIN_WHEEL_RIGHT_ENCODER_1) ? 1 : 0,
        READPIN_RAW(PIN_WHEEL_RIGHT_ENCODER_2) ? 1 : 0,
        READPIN(PIN_SENSOR_BOTTOM_LEFT) ? 1 : 0,
        READPIN(PIN_SENSOR_BOTTOM_MIDDLE) ? 1 : 0,
        READPIN(PIN_SENSOR_BOTTOM_RIGHT) ? 1 : 0,
        READPIN(PIN_WHEEL_LIFT_LEFT) ? 1 : 0,
        READPIN(PIN_WHEEL_LIFT_RIGHT) ? 1 : 0);
    // 2) IR (dock, arrière, milieu, télécommande), bumper, adaptateur
    cord_write_packet(200, JSON({"e":"sensors"
        ,"dockL":%d,"dockR":%d,"rearL":%d,"rearR":%d,"midL":%d,"midR":%d
        ,"irX":%d,"bumperL":%d,"bumperR":%d,"adapter":%d}),
        READPIN(PIN_DOCKING_RECEIVER_LEFT) ? 1 : 0,
        READPIN(PIN_DOCKING_RECEIVER_RIGHT) ? 1 : 0,
        READPIN_RAW(PIN_IR_RECEIVER_REAR_LEFT) ? 0 : 1, // actif LOW
        READPIN_RAW(PIN_IR_RECEIVER_REAR_RIGHT) ? 0 : 1,
        READPIN_RAW(PIN_RECEIVER_MID_LEFT) ? 1 : 0,
        READPIN_RAW(PIN_MID_RECEIVER_R) ? 1 : 0,
        READPIN(PIN_IC_SENSORS_X_IN) ? 1 : 0,
        READPIN(PIN_BUMPER_SWITCH_LEFT) ? 1 : 0,
        READPIN(PIN_BUMPER_SWITCH_RIGHT) ? 1 : 0,
        READPIN(PIN_ADAPTER_DETECT) ? 1 : 0);
}

void diag_mux_select(int n) {
    if (n < 0 || n > 6)
        return;
    I_MULSEL(IC_SENSORS, n);
    cord_write_packet(40, JSON({"e":"mux","n":%d,"x":%d}),
            n, READPIN(PIN_IC_SENSORS_X_IN) ? 1 : 0);
}
