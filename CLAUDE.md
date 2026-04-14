# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Commands

PlatformIO is installed at `~/.platformio/penv/Scripts/pio.exe`. Use it directly since `pio` is not on PATH.

```bash
# Build
~/.platformio/penv/Scripts/pio.exe run

# Build and upload to connected device
~/.platformio/penv/Scripts/pio.exe run --target upload

# Serial monitor (115200 baud)
~/.platformio/penv/Scripts/pio.exe device monitor

# Install/update library dependencies
~/.platformio/penv/Scripts/pio.exe pkg install
```

Target board: `adafruit_feather_esp32s3` (ESP32-S3, Arduino framework). Native USB-CDC — the USB-C port is the serial monitor port.

## Architecture

A subscribe-only MQTT dashboard that renders live water-system values on a 7.5" 800×480 tricolor eInk display. The device receives values, stores them, and re-renders on a timer. It never publishes sensor data.

**Hardware stack:**
- Adafruit Feather ESP32-S3 (onboard WiFi — no co-processor)
- 7.5" 800×480 tricolor eInk panel (UC8179 / `ThinkInk_750_Tricolor_AABMFGNR`)
- eInk Feather Friend (#4446) with 32KB SRAM — stacks directly on the Feather, shares main SPI bus (SCK=36, MOSI=35, MISO=37)

### Module breakdown

All modules are header-only (`.h` only, no `.cpp`):

- **`config.h`** — single source of truth for all parameters: EPD pin assignments, display dimensions, refresh interval, WiFi/MQTT credentials (via `mySecrets.h`), NTP config, and the `TILES[]` array that defines what data is displayed.
- **`mySecrets.h`** — WiFi SSID/pass, MQTT broker address/credentials, and device client ID.
- **`wifiComs.h`** — WiFi connect/reconnect, NTP time sync via ESP32 SNTP daemon (`configTzTime`), and time accessors `getTimeString()` / `getTimeInt()` (identical API to the water-monitor project).
- **`mqttClient.h`** — PubSubClient setup, exponential-backoff reconnect, MQTT callback that matches incoming topics to tiles and parses JSON or raw payloads. Owns the `DisplayData` namespace (per-tile value strings + freshness flags).
- **`displayMgr.h`** — Adafruit EPD/GFX rendering. Draws header (title + timestamp + MQTT status) and one tile per `TILES[]` entry. Alternates full/partial refresh based on `Config::Display::fullRefreshEvery`.

### Adding or changing displayed values

Edit `Config::TILES[]` in `config.h` — that is the only file that needs to change. Each `DataTile` entry specifies:
- `label` — short label shown in RED above the value
- `topic` — full MQTT topic to subscribe to
- `jsonKey` — key to extract from a JSON payload (`""` = treat payload as a raw string)
- `unit` — appended after the value (e.g. `" GPM"`, `"%"`)
- `decimals` — decimal places for numeric display (`-1` = raw string passthrough)

Max 6 tiles (2 rows × 3 columns). A `static_assert` in `config.h` enforces this at compile time.

### Display refresh behavior

- **Timer-driven:** re-renders every `Config::Display::refreshIntervalMs` (default 60 s).
- **Data-driven:** any module can call `displayRequestRender()` to trigger an immediate render on the next `loop()` tick.
- **Full vs. partial:** a full (slow, ghost-clearing) refresh runs every `fullRefreshEvery` renders (default every 10th). All other renders use the faster partial mode.

### Relationship to the water-monitor project

This project consumes the MQTT topics published by the `childFlowTank` firmware. The topic names and JSON field names in `TILES[]` must match what that firmware publishes (e.g. `flow/simpleFlowData` → `flow10s`, `tank/data` → `level_pct`). The `wifiComs.h` time API (`getTimeString`, `getTimeInt`) is intentionally identical between the two projects.
