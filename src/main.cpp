// =============================================================
//  main.cpp  —  Adafruit RP2040 ThinkInk + 7.5" Tricolor eInk
//               MQTT data display  (subscribe-only)
//
//  Hardware:
//    • Adafruit Feather RP2040 ThinkInk (#5727)
//    • 7.5" 800×480 Tri-Color eInk bare display (#6415) via 24-pin FPC
//    • Adafruit AirLift FeatherWing (#4264) — ESP32 WiFi co-processor
//
//  Flow:
//    setup()  : hardware init → WiFi → NTP → MQTT subscribe → first render
//    loop()   : MQTT keep-alive → timed re-render every minute
//
//  To add/change displayed values: edit Config::TILES[] in config.h.
// =============================================================

#include <Arduino.h>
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

// ------------------------------------------------------------------
void setup() {
    Serial.begin(115200);
    delay(1500);
    Serial.println("\n=== eInk Water Display booting ===");

    // 1) eInk display — init first so we can show a splash/status
    displaySetup();

    // 2) WiFi hardware (AirLift co-processor)
    initWiFiHardware();
    connectToWiFi();

    // 3) NTP time (WiFi must be up)
    // (called inside connectToWiFi() on success)

    // 4) MQTT subscriber setup
    mqttSetup();
    mqttConnect();

    // 5) First render — shows "--" placeholders until MQTT data arrives
    lastRenderMs = millis();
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
        displayRender();
    }

    // --- Immediate render if new data arrived and was explicitly requested ---
    // (call displayRequestRender() from anywhere to trigger a refresh)
    if (!timerFired && displayRenderRequested()) {
        displayRender();
    }

    // Small yield to keep the RP2040 USB stack happy
    delay(10);
}
