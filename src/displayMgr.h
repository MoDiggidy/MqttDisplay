#pragma once
// =============================================================
//  displayMgr.h  —  Rendering for the 7.5" 800x480 tricolor
//                   eInk panel via Adafruit EPD + GFX.
//
//  Hardware: eInk Feather Friend w/ 32KB SRAM (#4446) stacked
//  on the ESP32-S3 Feather.  The SRAM chip buffers the full
//  frame so the ESP32-S3's internal RAM is not consumed.
//
//  Display object: ThinkInk_750_Tricolor_AABMFGNR (UC8179)
//  with explicit GPIO pin args from Config::EPD.
//
//  Colors available: EPD_BLACK, EPD_RED, EPD_WHITE
// =============================================================

#include "Adafruit_ThinkInk.h"
#include "config.h"
#include "mqttClient.h"   // DisplayData::values[]
#include "wifiComs.h"     // getTimeString()

// ------------------------------------------------------------------
// Display object
//
// Constructor: ThinkInk_750_Tricolor_AABMFGNR(DC, RST, CS, SRCS, BUSY, spi)
//
// Unlike the RP2040 ThinkInk which has a dedicated SPI1 bus and
// PIN_EPD_* aliases, the eInk Feather Friend shares the main SPI
// bus.  We pass explicit GPIO numbers from Config::EPD and use
// the default &SPI object (FSPI on ESP32-S3).
//
// SRAM_CS is a real pin (6) — the 32KB SRAM chip on the Friend
// handles frame buffering so the ESP32 heap is not used.
// ------------------------------------------------------------------
ThinkInk_750_Tricolor_AABMFGNR display(
    Config::EPD::DC,
    Config::EPD::RST,
    Config::EPD::CS,
    Config::EPD::SRCS,
    Config::EPD::BUSY,
    &SPI    // main SPI bus (FSPI) — SCK=36, MOSI=35, MISO=37 on ESP32-S3
);

// ------------------------------------------------------------------
// Module state
// ------------------------------------------------------------------
static uint16_t _refreshCount  = 0;
static bool    _displayStarted = false;
static bool    _renderRequested = false;

// ------------------------------------------------------------------
// Helper: draw header bar
// ------------------------------------------------------------------
static void _drawHeader() {
    using namespace Config;

    display.drawFastHLine(0, Layout::HEADER_H + 8, Display::WIDTH, EPD_BLACK);

    // Title in RED
    display.setTextColor(EPD_RED);
    display.setTextSize(3);
    display.setCursor(Layout::HEADER_X, Layout::HEADER_Y);
    display.print("6556 Water Monitor");

    // Timestamp in BLACK, right-aligned
    String ts = getTimeString("DateTime");
    display.setTextColor(EPD_BLACK);
    display.setTextSize(2);
    int tsX = Display::WIDTH - (int)ts.length() * 12 - Layout::HEADER_X;
    if (tsX < 0) tsX = Layout::HEADER_X;
    display.setCursor(tsX, Layout::HEADER_Y + 6);
    display.print(ts);

    // MQTT status, small text
    display.setTextSize(1);
    display.setTextColor(EPD_BLACK);
    display.setCursor(Layout::HEADER_X, Layout::HEADER_Y + 40);
    display.print(mqttConnected() ? "MQTT: connected" : "MQTT: offline");
}

// ------------------------------------------------------------------
// Helper: draw one data tile at grid index [idx]
// ------------------------------------------------------------------
static void _drawTile(int idx) {
    using namespace Config;

    const DataTile& tile = TILES[idx];
    const int x  = Layout::tileX(idx);
    const int y  = Layout::tileY(idx);
    const int w  = Layout::TILE_W;
    const int h  = Layout::TILE_H;
    const int px = Layout::TILE_PAD;

    // Tile border
    display.drawRect(x, y, w, h, EPD_BLACK);

    // Label — RED, size 2
    display.setTextColor(EPD_RED);
    display.setTextSize(2);
    display.setCursor(x + px, y + px);
    display.print(tile.label);

    // Value — BLACK, size 4 (~32px tall), horizontally centered
    display.setTextColor(EPD_BLACK);
    display.setTextSize(4);

    const String& val = DisplayData::values[idx];
    int charPx = 6 * 4;
    int strPx  = (int)val.length() * charPx;
    int cx     = x + (w - strPx) / 2;
    if (cx < x + px) cx = x + px;
    int cy = y + h / 2;

    display.setCursor(cx, cy);
    display.print(val);
}

// ------------------------------------------------------------------
// Public API
// ------------------------------------------------------------------

void displaySetup() {
    Serial.println("[EPD] Initialising display...");
    display.begin();
    display.setRotation(0);    // landscape; flip to 2 if panel appears upside-down
    display.clearBuffer();
    display.display(true);     // full refresh to clear any residual image
    _displayStarted = true;
    Serial.println("[EPD] Ready.");
}

void displayRender(bool forceFullRefresh = false) {
    if (!_displayStarted) return;

    bool doFull = forceFullRefresh ||
                  (_refreshCount % Config::Display::fullRefreshEvery == 0);

    Serial.printf("[EPD] Rendering (%s refresh)...\n",
                  doFull ? "full" : "partial");

    display.clearBuffer();
    _drawHeader();
    for (int i = 0; i < Config::TILE_COUNT; i++) _drawTile(i);
    display.display(doFull);

    _refreshCount++;
    DisplayData::clearFresh();
    Serial.println("[EPD] Done.");
}

void displayRequestRender() { _renderRequested = true; }

bool displayRenderRequested() {
    if (_renderRequested) { _renderRequested = false; return true; }
    return false;
}
