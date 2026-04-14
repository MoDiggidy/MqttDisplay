#pragma once
// =============================================================
//  wifiComs.h  —  WiFi (onboard ESP32-S3) + NTP time
//
//  The ESP32-S3 Feather has onboard 2.4GHz WiFi — no external
//  co-processor needed.  Uses the native ESP32 WiFi.h stack,
//  matching the pattern in the water-monitor project's wifiComs.
// =============================================================

#include <WiFi.h>
#include "time.h"
#include "config.h"

// ------------------------------------------------------------------
// Globals
// ------------------------------------------------------------------
extern bool          isNtpTimeConnected;
extern unsigned long wifiCheckMs;
extern unsigned long lastWaitLogMs;

// ------------------------------------------------------------------
// Forward declarations
// ------------------------------------------------------------------
void connectToWiFi();
void checkWiFiReconnect();
bool isWifiConnected();
void initTime();
void updateTimeCache();
String getTimeString(const String& key);
int   getTimeInt(const String& key);

// ------------------------------------------------------------------
// Implementation
// ------------------------------------------------------------------
#ifndef WIFICOMS_IMPL
#define WIFICOMS_IMPL

bool          isNtpTimeConnected = false;
unsigned long wifiCheckMs        = 0;
unsigned long lastWaitLogMs      = 0;

// ------------------------------------------------------------------
// WiFi
// ------------------------------------------------------------------
bool isWifiConnected() {
    return WiFi.status() == WL_CONNECTED;
}

void connectToWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.begin(Config::WiFiCfg::ssid(), Config::WiFiCfg::pass());

    Serial.printf("[WiFi] Connecting to %s", Config::WiFiCfg::ssid());
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED &&
           millis() - start < Config::WiFiCfg::connectTimeoutMs) {
        delay(500);
        Serial.print(".");
    }
    Serial.println();

    if (isWifiConnected()) {
        Serial.printf("[WiFi] Connected. IP: %s  RSSI: %d dBm\n",
                      WiFi.localIP().toString().c_str(), WiFi.RSSI());
        initTime();
    } else {
        Serial.printf("[WiFi] Failed. status=%d\n", WiFi.status());
    }
}

void checkWiFiReconnect() {
    if (isWifiConnected()) return;

    unsigned long now = millis();
    if (now - lastWaitLogMs >= 5000UL) {
        Serial.println("[WiFi] Not connected, waiting...");
        lastWaitLogMs = now;
    }
    if (now - wifiCheckMs < Config::WiFiCfg::reconnectIntervalMs) return;

    wifiCheckMs = now;
    Serial.println("[WiFi] Reconnecting...");
    WiFi.disconnect(true);
    connectToWiFi();
}

// ------------------------------------------------------------------
// Time / NTP  — mirrors the water-monitor wifiComs pattern exactly:
// configTzTime() + getLocalTime() with the Posix TZ string.
// ------------------------------------------------------------------
void initTime() {
    if (!isWifiConnected()) { Serial.println("[NTP] No WiFi, skipped."); return; }

    configTzTime(Config::TimeCfg::tz(), Config::TimeCfg::ntpServer());
    Serial.print("[NTP] Syncing");

    struct tm timeinfo;
    unsigned long start = millis();
    while (!getLocalTime(&timeinfo)) {
        if (millis() - start > Config::TimeCfg::ntpTimeoutMs) {
            Serial.println("\n[NTP] Timeout.");
            isNtpTimeConnected = false;
            return;
        }
        delay(500);
        Serial.print(".");
    }
    Serial.println(" OK");
    isNtpTimeConnected = true;
}

// updateTimeCache() is a no-op here — getLocalTime() always returns
// fresh data from the ESP32 SNTP daemon.  The function exists so
// main.cpp can call it without needing an #ifdef.
void updateTimeCache() {
    // ESP32 SNTP updates in the background; nothing to do manually.
}

// ------------------------------------------------------------------
// Time accessors — identical API to the water-monitor project
// ------------------------------------------------------------------
int getTimeInt(const String& key) {
    if (!isNtpTimeConnected) return -1;
    struct tm t;
    if (!getLocalTime(&t)) return -1;

    if (key == "Year")         return t.tm_year + 1900;
    if (key == "Month")        return t.tm_mon  + 1;
    if (key == "Day")          return t.tm_mday;
    if (key == "Hour")         return t.tm_hour;
    if (key == "Minute")       return t.tm_min;
    if (key == "Second")       return t.tm_sec;
    if (key == "MinutesToday") return t.tm_hour * 60 + t.tm_min;
    return -1;
}

String getTimeString(const String& key) {
    if (!isNtpTimeConnected) return "--:--";
    struct tm t;
    if (!getLocalTime(&t)) return "--:--";

    char buf[32];
    if      (key == "DateTime")    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &t);
    else if (key == "Date")        strftime(buf, sizeof(buf), "%Y-%m-%d",           &t);
    else if (key == "Time")        strftime(buf, sizeof(buf), "%H:%M:%S",           &t);
    else if (key == "DateTimeMin") strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M",     &t);
    else return "--:--";
    return String(buf);
}

#endif // WIFICOMS_IMPL
