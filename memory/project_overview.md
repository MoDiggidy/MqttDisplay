---
name: Project Overview
description: Architecture, hardware stack, and module breakdown for the MqttDisplay project
type: project
---

Subscribe-only MQTT dashboard on a 7.5" 800×480 tricolor eInk display. Receives water-system values from the `childFlowTank` firmware via MQTT and re-renders on a 60 s timer.

**Hardware:**
- Adafruit Feather ESP32-S3 (#5323) — onboard WiFi, no co-processor
- eInk Feather Friend w/ 32KB SRAM (#4446) — stacked directly, shares main SPI bus
- 7.5" 800×480 tricolor eInk panel (UC8179 / ThinkInk_750_Tricolor_AABMFGNR)

**Modules (all header-only):**
- `config.h` — all parameters + `TILES[]` array (edit here to change displayed values)
- `mySecrets.h` — WiFi/MQTT credentials
- `wifiComs.h` — WiFi connect/reconnect, ESP32 native SNTP time
- `mqttClient.h` — PubSubClient + exponential backoff + DisplayData store
- `displayMgr.h` — Adafruit EPD/GFX rendering, full/partial refresh alternation

**Why:** Displays live water-system values (flow rates GPM, tank levels %) published by childFlowTank firmware. Topics and JSON keys in TILES[] must match what childFlowTank publishes.
