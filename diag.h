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

// Mode diagnostic hardware (banc de test, voir docs/audit-hardware.md) :
// la carte peut rester hors du robot (alim batterie + port "USB" = UART CORD).
// Commandes CORD :
//   {"c":"pins"}      -> événement {"e":"pins",...} avec l'état de toutes les
//                        broches à vérifier (encodeurs, chute, lift, IR dock,
//                        IR arrière/milieu, télécommande, bumper, adaptateur)
//   {"c":"mux","n":N} -> sélectionne le canal N (0..6) du multiplexeur
//                        IC_SENSORS et rapporte X_IN : {"e":"mux","n":N,"x":0|1}

void diag_report_pins(void);
void diag_mux_select(int n);
