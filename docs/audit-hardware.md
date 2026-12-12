# Audit hardware des capteurs — SR8730 (phase 0.5.6)

État des capteurs de navigation, croisant le pinout firmware (`pinout.h`), le
démontage documenté (`docs/teardown/README.md`, SR8855 = même PCB) et l'audit
`docs/audit.md` (Q3). **Bloquant pour la Phase 2 (odométrie/navigation).**

## Synthèse

| Capteur | Broches (`pinout.h`) | État | Lecture firmware |
|---|---|---|---|
| Encodeurs roues (quadrature 2 voies/roue) | `PIN_WHEEL_LEFT_ENCODER_1/2` = RD8/RD9, `PIN_WHEEL_RIGHT_ENCODER_1/2` = RD11/RD10 | Broches documentées, présence physique **à confirmer au multimètre** (niveau actif `?` inconnu) | ❌ non lu (`wheels.c` quasi vide) |
| Encodeur brosse principale | `PIN_BRUSH_MAIN_ENCODER` = RB5 | Documenté | ❌ non lu |
| Capteurs de chute « bottom » ×3 | RB8 (droit), RB10 (milieu), RB11 (gauche), actifs HIGH | Documentés | ❌ non lus (`sensors.c`) |
| Capteurs roue soulevée ×2 | `PIN_WHEEL_LIFT_LEFT/RIGHT` = RD6/RD7, actifs LOW | Documentés | ❌ non lus |
| Récepteurs IR dock (homing) | `PIN_DOCKING_RECEIVER_LEFT/RIGHT` = RA14/RA15, actifs LOW | Documentés | ❌ non lus |
| Récepteurs IR arrière ×2 | `PIN_IR_RECEIVER_REAR_LEFT` = RF6, `PIN_IR_RECEIVER_REAR_RIGHT` = RE8, actifs LOW | Documentés | ❌ non lus |
| Récepteurs IR milieu | `PIN_RECEIVER_MID_LEFT` = RA10, `PIN_MID_RECEIVER_R` = RG8 | Documentés, actif `?` | ❌ non lus |
| IMU (gyroscope) | **CruizCore R1050K** confirmé au démontage (photo 16), alim `PIN_ACCELGYRO_POWER` = PF7 (active LOW), liaison **UART série** (trames `%CruizCore R1K...`) | ✅ **confirmé physiquement** | ❌ aucun driver (`spi.c` existe mais inutilisé ; le R1050K est en UART, pas SPI) |
| Caméra | Module caméra sur panneau supérieur (carte TCC8300) | Présente mais hors scope PIC32 | ❌ |

## Réponses à Q3 de l'audit

- **Encodeurs de roues** : présents au pinout (4 broches quadrature + 1 brosse).
  À valider sur le robot (continuité RD8/RD9/RD10/RD11 vers les moteurs de roues).
- **IMU** : **oui** — gyroscope CruizCore R1050K (Microinfinity), manuel public,
  dialogue UART. Pas un accéléromètre 3 axes : sert à la dérive angulaire
  (odométrie inertielle), pas à la détection de chute.
- **Récepteurs IR dock** : oui, RA14/RA15 (+ arrière RF6/RE8) — base du homing.

## Conséquences

- Phase 2.1/2.2 (encodeurs + odométrie) : faisable, pins connues.
- Phase 2.6 (IMU) : driver **UART** à écrire pour le CruizCore R1050K
  (pas SPI) — à confirmer sur le robot (niveau logique 3,3 V, baud à déterminer
  depuis le manuel Microinfinity).
- Phase 2.3/2.4/2.5 (chute, roue levée, IR dock) : simples lectures GPIO,
  pins connues.

## Reste à faire sur le hardware physique

- [ ] Continuité au multimètre : RD8–RD11 (encodeurs), RB8/RB10/RB11 (chute),
      RD6/RD7 (lift), RA14/RA15 (IR dock), PF7 (alim gyro).
- [ ] Identifier le baud et le protocole exact du CruizCore R1050K sur son UART.
- [ ] Noter ici les résultats mesurés (mettre à jour ce tableau).

## Mode diagnostic (sans remonter la carte dans le robot)

La carte mère peut rester **hors du châssis** pour le banc de test : il suffit de
l'alimenter (connecteur batterie 14,4 V ou alim de labo sur les pads batterie —
logique 3,3 V, **jamais de 5 V** sur les entrées du PIC32) et de brancher le port
« USB » du dessus, qui est l'UART CORD du PIC32 (`PIN_CONNECTION_RX/TX`).
Commandes CORD utiles (séparateur `0x1E`) :

- `{"c":"pins"}` → deux événements `{"e":"pins",...}` (encodeurs, chute, roues
  levées) et `{"e":"sensors",...}` (IR dock/arrière/milieu, IR télécommande `irX`,
  bumper, adaptateur) — remplace le multimètre pour lire l'état des broches ;
- `{"c":"mux","n":0..6}` → sélectionne le récepteur IR N du multiplexeur
  IC_SENSORS et rapporte `x` : permet de viser chaque récepteur avec la
  télécommande sans toucher au câblage.

Implémentation : `diag.c` (`diag_report_pins`, `diag_mux_select`), commandes
`pins`/`mux` dans `cordlib/cord_protocol.c`, tests `tests/test_diag.c`.
