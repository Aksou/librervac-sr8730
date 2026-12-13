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

// Phase 5.1 — veille. À l'entrée en MODE_SLEEPING (bouton power de la
// télécommande, voir remote.c), on coupe la PWM des moteurs (Timer3) et
// l'ADC batterie ; le balayage IR (remote_step) et la détection de base
// continuent de tourner dans la boucle principale et provoquent le réveil.
// Événements CORD : {"e":"sleep"} / {"e":"wake"}. La conso < 1 mA reste à
// mesurer sur le banc hardware.

#include "power.h"
#include "main.h"
#include "motors.h"
#include "battery.h"
#include "cordlib/cord_cordlib.h"
#include "cordlib/cord_hw.h"
#include "cordlib/cord_protocol.h"

static bool asleep;
static bool prev_docked;

void power_setup(void) {
    asleep = false;
    prev_docked = false;
}

bool power_is_asleep(void) {
    return asleep;
}

void power_step(void) {
    bool docked = hw_is_docked();
    // réveil sur front de détection de base (mise en charge pendant la
    // veille) — pas sur niveau, sinon impossible de s'éteindre sur la base
    if (asleep && docked && !prev_docked)
        cord_set_mode(MODE_IDLE);
    prev_docked = docked;
    if (cord_mode == MODE_SLEEPING && !asleep) {
        asleep = true;
        CloseTimer3();  // PWM moteurs arrêtée
        CloseADC10();   // mesure batterie arrêtée
        cord_write_packet(40, JSON({"e":"sleep"}));
    } else if (cord_mode != MODE_SLEEPING && asleep) {
        asleep = false;
        setup_motors();  // Timer3 + OC roués réouverts
        setup_battery(); // ADC réouvert
        cord_write_packet(40, JSON({"e":"wake"}));
    }
}
