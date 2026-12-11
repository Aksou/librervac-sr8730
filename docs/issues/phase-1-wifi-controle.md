---
title: "Phase 1 — WiFi & contrôle à distance"
labels: ["phase", "P1", "wifi", "dépriorisée"]
milestone: "Phase 1"
state: open
blocked_by: "Phase 0.5"
---

## 🎯 Objectif

**Priorité porteur** : donner au robot une connexion WiFi et une application de contrôle à distance. C'est la première brique visible pour l'utilisateur.

## 🧭 Stratégie retenue

**Piste A — TCC8300 embarqué + module WiFi soudé (retenue, décision porteur)** + **fallback — co-processeur externe (ESP32/ESP8266/RPi Zero W), dépriorisé**, et **dernier recours — ESP8266 sur le MCU**. Pistes documentées dans `docs/audit.md` §7 et `docs/plan.md` §Phase 1.

| | Piste A ⭐ TCC8300 embarqué | Fallback co-pro externe | Piste B ESP8266 sur MCU |
|---|---|---|---|
| Hardware | TCC8300 déjà soudé sur la carte mère + module WiFi (SDIO/USB, ex. TCMxxxx) soudé sur les pads « WIFI » | ESP32 (~4 €) / ESP8266 / RPi Zero W | ESP8266 (ESP-01) en commandes AT |
| Liaison | CORD ~550400 bauds sur `PIN_LEGACY_LINUX_BOARD_*` (pads « WIFI TEST ») | UART existant (`PIN_CONNECTION_RX/TX`) | UART ou SPI |
| Rôle co-pro | WiFi, web/WebSocket, carte, planification haut niveau | Idem | — |
| Rôle PIC32 | Temps réel inchangé | Temps réel inchangé | + pile TCP/IP uIP (très serré sur 32 Ko RAM) |
| Avantage clé | Zéro achat de carte, architecture native ; **mais** nécessite le rétro-engineering du TCC8300 (JTAG 2×8, dump flash, boot custom — datasheets sous NDA) | Zéro pression RAM/flash sur le PIC32, OTA du co-pro | Autonome, un seul board |

Le câblage `PIN_LEGACY_LINUX_BOARD_*` est **déjà prévu sur le PCB d'origine** — c'est l'architecture native du robot (voir `docs/teardown/README.md` : pads WIFI, JTAG 2×8 du TCC8300 photo 14).

## 📋 Checklist

- [ ] **1.1 — Étendre le protocole CORD**
  - Nouvelles commandes : `{"c":"wifi"}`, `{"c":"map"}`, `{"c":"navigate"}`, `{"c":"dock"}`, `{"c":"pause"}`
  - Événements : position, batterie, carte partielle
  - Augmenter `PROTOCOL_BUFFER_SIZE`/`PROTOCOL_TOKENS` si besoin (budget RAM !)
  - **Versionner le protocole CORD v1** (contrat figé entre les deux cerveaux)
- [ ] **1.2 — Piste A : TCC8300 embarqué + WiFi soudé (retenue)**
  - Rétro-ingénierie du TCC8300 : JTAG 2×8 (photo 14 du teardown), dump flash/RAM, identification du bootloader, boot custom
  - Soudure d'un module WiFi (SDIO/USB, ex. TCMxxxx) sur les pads « WIFI » ; repérage VCC/GND/RX/TX au multimètre
  - Handshake CORD ~550400 bauds sur `PIN_LEGACY_LINUX_BOARD_*`, watchdog de lien
  - Le daemon Linux tourne **sur le TCC8300** (sous-répertoire `linux/` ou projet frère)
- [ ] **1.3 — Fallback : co-processeur externe (dépriorisé) puis ESP8266 sur le PIC32**
  - ESP32/ESP8266/RPi Zero W en co-processeur sur UART si le TCC8300 reste bloqué
  - ESP-01 en commandes AT sur le PIC32 en dernier recours (évaluer uIP + HTTP sur 32 Ko RAM, WebSocket probablement exclu)
- [ ] **1.4 — Application de contrôle minimale**
  - Interface web/socket : joystick moteurs, start/stop nettoyage, retour dock
  - État batterie/capteurs, flux d'événements CORD
  - Langage : Rust (expérimentation) ou C/Go (vitesse) — au choix
- [ ] **1.5 — Sécurité de la liaison**
  - Watchdog de lien : si pas de commande pendant N s → arrêt moteurs
  - Gestion déconnexion/reconnexion propre

## ✅ Critères d'acceptation

- [ ] On peut piloter le robot (avancer, tourner, stop, dock) depuis un téléphone/PC en WiFi
- [ ] Les événements CORD (batterie, bumper, état) remontent en temps réel
- [ ] Déconnexion WiFi = arrêt sécurisé des moteurs (pas de robot fou)
- [ ] `make test` vert + CI 4 jobs verts
- [ ] Protocole CORD v1 documenté (`docs/cord-protocol.md`)

## 🗺 Références

- `docs/audit.md` §7 (pistes WiFi), §10 (architecture deux cerveaux)
- `docs/plan.md` Phase 1
- `docs/teardown/README.md` — pads WIFI, JTAG 2×8 du TCC8300 (photo 14), CruizCore R1050K
- Protocole CORD existant : `cordlib/cord_protocol.c`

## 🏷 Notes

- Bloqué par la **Phase 0.5** (watchdog + assainissement)
- **Dépriorisée** (décision porteur) : exécutée après la Phase 5, avant la Phase 4 (cartographie, dernière)
- Décision porteur : la piste ESP32 externe est **dépriorisée** au profit du **TCC8300 embarqué + module WiFi soudé** (1.2) — le daemon Linux tourne sur le TCC8300 (sous-répertoire `linux/` ou projet frère)
