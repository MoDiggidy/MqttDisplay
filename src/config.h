#pragma once
// =============================================================
//  config.h  —  ALL tunable parameters live here.
//               Change values in this file; don't scatter
//               magic numbers through the other modules.
// =============================================================

#include <Arduino.h>
#include "mySecrets.h"

namespace Config {

// =============================================================
// Hardware — eInk Feather Friend pin assignments
//
// The eInk Feather Friend (#4446) stacks directly on the
// ESP32-S3 Feather and uses the standard Feather SPI header
// pins.  These GPIO numbers are fixed by the PCB traces and
// match every Adafruit Feather board (32u4, M0, M4, ESP32, S2,
// S3, nRF52, etc.).
//
//   Feather label  GPIO  Function
//   ─────────────  ────  ────────────────────────────────
//   SCK            36    SPI clock  (automatic, no define needed)
//   MOSI / MO      35    SPI data   (automatic)
//   MISO / MI      37    SPI data   (automatic, used by SRAM)
//   D10             9    EPD chip-select  ← ECS on Friend silk
//   D9             10    EPD data/command ← D/C on Friend silk
//   D6              6    SRAM chip-select ← SRCS on Friend silk
//   D5              5    EPD reset        ← RST on Friend silk
//   D13            13    EPD busy         ← BUSY on Friend silk
//
// RST and BUSY can each be set to -1 to disable (uses a fixed
// delay instead), but connecting them gives faster, more
// reliable updates — recommended for the 7.5" panel.
// =============================================================
namespace EPD {
    constexpr int DC    =  9;   // Data/Command   (Feather D10 pad → GPIO 9)
    constexpr int CS    = 10;   // eInk CS        (Feather D9  pad → GPIO 10)
    constexpr int SRCS  =  6;   // SRAM CS        (Feather D6  pad → GPIO 6)
    constexpr int RST   =  5;   // Reset          (Feather D5  pad → GPIO 5)  — set -1 to share with MCU reset
    constexpr int BUSY  = 13;   // Busy detect    (Feather D13 pad → GPIO 13) — set -1 to use fixed delay
}

// =============================================================
// Display
// =============================================================
namespace Display {
    constexpr int WIDTH  = 800;
    constexpr int HEIGHT = 480;

    // How often to refresh the display and re-fetch MQTT data
    constexpr unsigned long refreshIntervalMs = 60000UL;  // 1 minute

    // Full (slow) refresh every N renders to clear ghosting.
    // Set to 1 to always do a full refresh.
    constexpr uint8_t fullRefreshEvery = 10;
}

// =============================================================
// Layout — tile grid
//
//   ┌──────────────────────────────────────────┐
//   │          HEADER  (title + timestamp)     │  y=0..59
//   ├────────────┬───────────┬─────────────────┤
//   │  TILE[0]   │  TILE[1]  │    TILE[2]      │  y=80..239
//   ├────────────┼───────────┼─────────────────┤
//   │  TILE[3]   │  TILE[4]  │    TILE[5]      │  y=260..479
//   └────────────┴───────────┴─────────────────┘
// =============================================================
namespace Layout {
    constexpr int HEADER_X     = 8;
    constexpr int HEADER_Y     = 8;
    constexpr int HEADER_H     = 60;

    constexpr int TILE_COLS    = 3;
    constexpr int TILE_ROWS    = 2;
    constexpr int TILE_W       = Display::WIDTH  / TILE_COLS;
    constexpr int TILE_H       = (Display::HEIGHT - HEADER_H - 20) / TILE_ROWS;
    constexpr int TILE_START_Y = HEADER_H + 20;
    constexpr int TILE_PAD     = 8;

    constexpr int tileX(int idx) { return (idx % TILE_COLS) * TILE_W; }
    constexpr int tileY(int idx) { return TILE_START_Y + (idx / TILE_COLS) * TILE_H; }
}

// =============================================================
// WiFi  (credentials from mySecrets.h)
// =============================================================
namespace WiFiCfg {
    inline const char* ssid()    { return SECRET_SSID; }
    inline const char* pass()    { return SECRET_PASS; }
    constexpr unsigned long connectTimeoutMs    = 15000UL;
    constexpr unsigned long reconnectIntervalMs = 60000UL;
}

// =============================================================
// MQTT  (credentials from mySecrets.h)
// =============================================================
namespace MQTT {
    inline const char* server()   { return MQTT_SERVER; }
    constexpr uint16_t port()     { return MQTT_PORT_NUM; }
    inline const char* user()     { return MQTT_USER; }
    inline const char* pass()     { return MQTT_PASS; }
    inline const char* clientId() { return MQTT_CLIENT_ID; }

    constexpr unsigned long backoffMinMs = 2000UL;
    constexpr unsigned long backoffMaxMs = 60000UL;

    inline String lwt()    { return String("6556/display/") + clientId() + "/lwt"; }
    inline String status() { return String("6556/display/") + clientId() + "/status"; }
}

// =============================================================
// NTP / Time
// =============================================================
namespace TimeCfg {
    inline const char* ntpServer() { return "pool.ntp.org"; }
    inline const char* tz()        { return "PST8PDT,M3.2.0/2,M11.1.0/2"; }
    constexpr unsigned long ntpTimeoutMs = 12000UL;
}

// =============================================================
// Data tiles — EDIT THIS to add/change displayed values.
//
// Each DataTile subscribes to one MQTT topic and occupies one
// grid cell.  Fields:
//   label    — short label in RED above the value
//   topic    — full MQTT topic string
//   jsonKey  — key to extract from a JSON payload ("" = raw string)
//   unit     — appended after the value (e.g. " GPM", "%")
//   decimals — decimal places for numeric display (-1 = raw string)
//
// Max 6 tiles (2 rows × 3 cols).  The static_assert below
// will catch it at compile time if you add too many.
// =============================================================
struct DataTile {
    const char* label;
    const char* topic;
    const char* jsonKey;
    const char* unit;
    int         decimals;
};

// ---- EDIT THESE ----
static const DataTile TILES[] = {
    // idx 0 — top-left
    {
        "Domestic Flow",
        "6556/water/domesticMainFlow/flow/simpleFlowData",
        "flow10s",
        " GPM",
        1
    },
    // idx 1 — top-center
    {
        "Irrigation Flow",
        "6556/water/irrigationMainFlow/flow/simpleFlowData",
        "flow10s",
        " GPM",
        1
    },
    // idx 2 — top-right
    {
        "Bypass Flow",
        "6556/water/irrigationBypassFlow/flow/simpleFlowData",
        "flow10s",
        " GPM",
        1
    },
    // idx 3 — bottom-left
    {
        "Domestic Tank",
        "6556/water/domesticTank/tank/data",
        "level_pct",
        "%",
        0
    },
    // idx 4 — bottom-center
    {
        "Raw Tank",
        "6556/water/rawTank/tank/data",
        "level_pct",
        "%",
        0
    },
    // idx 5 — bottom-right
    {
        "Irrigation Tank",
        "6556/water/irrigationTank/tank/data",
        "level_pct",
        "%",
        0
    },
};

constexpr int TILE_COUNT = sizeof(TILES) / sizeof(TILES[0]);

static_assert(TILE_COUNT <= Layout::TILE_COLS * Layout::TILE_ROWS,
              "Too many DataTiles — max 6 for the 2x3 grid");

} // namespace Config
