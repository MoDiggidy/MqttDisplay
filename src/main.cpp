// =============================================================
//  main.cpp  —  Adafruit Feather ESP32-S3 + 7.5" Tricolor eInk
//               MQTT data display  (subscribe-only)
//
//  Hardware:
//    • Adafruit Feather ESP32-S3 (#5323) — onboard WiFi
//    • eInk Feather Friend w/ 32KB SRAM (#4446) — stacked directly
//    • 7.5" 800×480 Tri-Color eInk panel (UC8179)
//
//  Flow:
//    setup()  : display init → WiFi → NTP → MQTT subscribe → first render
//    loop()   : MQTT keep-alive → timed re-render every minute
//
//  To add/change displayed values: edit Config::TILES[] in config.h.
// =============================================================

#include <Arduino.h>
#include <esp_task_wdt.h>
#include "config.h"
#include "wifiComs.h"
#include "mqttClient.h"
#include "displayMgr.h"

// ------------------------------------------------------------------
// Loop timers
// ------------------------------------------------------------------
static unsigned long lastRenderMs     = 0;
static unsigned long lastNtpUpdateMs  = 0;
static unsigned long lastWifiCheckMs  = 0;

constexpr unsigned long NTP_UPDATE_INTERVAL_MS  = 5UL * 60UL * 1000UL;  // 5 min
constexpr unsigned long WIFI_CHECK_INTERVAL_MS  = 10UL * 1000UL;         // 10 s
constexpr unsigned long STALE_DATA_REBOOT_MS    = 2UL * 60UL * 60UL * 1000UL;  // 2 h

// ------------------------------------------------------------------
void setup() {
    Serial.begin(115200);
    delay(1500);
    Serial.println("\n=== eInk Water Display booting ===");

    // Hardware watchdog — reboots if loop stalls for > 60 s
    esp_task_wdt_init(60, true);
    esp_task_wdt_add(NULL);

    // 1) eInk display — init first so we can show a splash/status
    displaySetup();

    // 2) WiFi
    connectToWiFi();

    // 3) NTP time (called inside connectToWiFi() on success)

    // 4) MQTT subscriber setup
    mqttSetup();
    mqttConnect();

    // 5) First render — shows "--" placeholders until MQTT data arrives
    lastRenderMs = millis();
    esp_task_wdt_reset();  // give a fresh 60 s window for the blocking EPD refresh
    displayRender(true);   // full refresh on boot

    Serial.println("=== Setup complete. Entering loop. ===");
}

// ------------------------------------------------------------------
void loop() {
    unsigned long now = millis();

    // --- WiFi health check ---
    if (now - lastWifiCheckMs >= WIFI_CHECK_INTERVAL_MS) {
        lastWifiCheckMs = now;
        checkWiFiReconnect();
    }

    // --- MQTT keep-alive and message dispatch ---
    mqttLoop();

    // --- Periodic NTP update to keep time fresh ---
    if (now - lastNtpUpdateMs >= NTP_UPDATE_INTERVAL_MS) {
        lastNtpUpdateMs = now;
        updateTimeCache();
    }

    // --- Scheduled display refresh (every Config::Display::refreshIntervalMs) ---
    bool timerFired = (now - lastRenderMs >= Config::Display::refreshIntervalMs);

    if (timerFired) {
        lastRenderMs = now;
        updateTimeCache();   // refresh time just before rendering
        esp_task_wdt_reset();
        displayRender();
    }

    // --- Immediate render if new data arrived and was explicitly requested ---
    if (!timerFired && displayRenderRequested()) {
        esp_task_wdt_reset();
        displayRender();
    }

    // --- Reboot if no MQTT data received for 2 hours ---
    if (mqttDataAgeMs() > STALE_DATA_REBOOT_MS) {
        Serial.println("[WATCHDOG] No MQTT data for 2 hours — rebooting.");
        esp_restart();
    }

    esp_task_wdt_reset();
    yield();
}
