#pragma once
// =============================================================
//  mqttClient.h  —  MQTT subscriber for the eInk display.
//
//  This device is subscribe-only: it receives values from the
//  broker and stores them in the DisplayData store.
//
//  Pattern mirrors the water-monitor project:
//    - PubSubClient with exponential backoff
//    - LWT so the broker knows when the display goes offline
//    - ArduinoJson for payload parsing
//    - Central topic registry driven by Config::TILES[]
// =============================================================

#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include "config.h"
#include "wifiComs.h"

// ------------------------------------------------------------------
// Display data store — one string value per tile, updated on receipt
// ------------------------------------------------------------------
namespace DisplayData {
    // Raw display string for each tile ("--" = not yet received)
    static String        values[Config::TILE_COUNT];
    static bool          fresh[Config::TILE_COUNT];   // true = new data since last render
    static bool          anyFresh   = false;
    static unsigned long lastDataMs = 0;   // millis() of last received message

    static void init() {
        for (int i = 0; i < Config::TILE_COUNT; i++) {
            values[i] = "--";
            fresh[i]  = false;
        }
        lastDataMs = millis();
    }

    static void set(int idx, const String& v) {
        if (idx < 0 || idx >= Config::TILE_COUNT) return;
        values[idx]  = v;
        fresh[idx]   = true;
        anyFresh     = true;
        lastDataMs   = millis();
    }

    static void clearFresh() {
        anyFresh = false;
        for (int i = 0; i < Config::TILE_COUNT; i++) fresh[i] = false;
    }
}

// ------------------------------------------------------------------
// MQTT internals
// ------------------------------------------------------------------
static WiFiClient   _mqttWifiClient;
static PubSubClient _mqttClient(_mqttWifiClient);

static unsigned long _nextMqttAttemptMs = 0;
static unsigned long _mqttBackoffMs     = Config::MQTT::backoffMinMs;
static char          _lwtTopic[64];

// ------------------------------------------------------------------
// Callback — matches incoming topic to a tile, extracts value
// ------------------------------------------------------------------
static void _mqttCallback(char* topic, byte* payload, unsigned int length) {
    String tStr(topic);
    String msg((char*)payload, length);

    Serial.printf("[MQTT] %s => %s\n", topic, msg.c_str());

    // Find which tile owns this topic
    for (int i = 0; i < Config::TILE_COUNT; i++) {
        if (tStr != Config::TILES[i].topic) continue;

        const Config::DataTile& tile = Config::TILES[i];
        String displayVal;

        // --- JSON payload ---
        if (tile.jsonKey && tile.jsonKey[0] != '\0') {
            JsonDocument doc;
            DeserializationError err = deserializeJson(doc, msg);
            if (err) {
                Serial.printf("[MQTT] JSON parse error on tile %d: %s\n",
                              i, err.c_str());
                DisplayData::set(i, "ERR");
                return;
            }
            JsonVariant v = doc[tile.jsonKey];
            if (v.isNull()) {
                Serial.printf("[MQTT] Key '%s' not found in payload\n",
                              tile.jsonKey);
                DisplayData::set(i, "?");
                return;
            }
            if (tile.decimals >= 0) {
                float fv = v.as<float>();
                char buf[24];
                dtostrf(fv, 1, tile.decimals, buf);
                displayVal = String(buf) + tile.unit;
            } else {
                displayVal = v.as<String>() + tile.unit;
            }
        }
        // --- Raw string payload ---
        else {
            if (tile.decimals >= 0) {
                float fv = msg.toFloat();
                char buf[24];
                dtostrf(fv, 1, tile.decimals, buf);
                displayVal = String(buf) + tile.unit;
            } else {
                displayVal = msg + tile.unit;
            }
        }

        DisplayData::set(i, displayVal);
        return;
    }
    // No matching tile — silently ignore
}

// ------------------------------------------------------------------
// Public API
// ------------------------------------------------------------------

void mqttSetup() {
    DisplayData::init();
    snprintf(_lwtTopic, sizeof(_lwtTopic), "6556/display/%s/lwt",
             Config::MQTT::clientId());
    _mqttClient.setServer(Config::MQTT::server(), Config::MQTT::port());
    _mqttClient.setCallback(_mqttCallback);
    _mqttClient.setBufferSize(1024);
}

bool mqttConnect(bool force = false) {
    if (_mqttClient.connected() && !force) return true;
    if (!isWifiConnected()) return false;
    if (_nextMqttAttemptMs && millis() < _nextMqttAttemptMs) return false;

    Serial.printf("[MQTT] Connecting as %s ...", Config::MQTT::clientId());

    bool ok = _mqttClient.connect(
        Config::MQTT::clientId(),
        Config::MQTT::user(),
        Config::MQTT::pass(),
        _lwtTopic,  // LWT topic
        /*qos=*/1, /*retain=*/true,
        "offline"
    );

    if (!ok) {
        Serial.printf(" failed rc=%d backoff=%lums\n",
                      _mqttClient.state(), _mqttBackoffMs);
        _nextMqttAttemptMs = millis() + _mqttBackoffMs;
        _mqttBackoffMs = min(_mqttBackoffMs * 2UL, Config::MQTT::backoffMaxMs);
        return false;
    }

    Serial.println(" connected.");
    _mqttBackoffMs     = Config::MQTT::backoffMinMs;
    _nextMqttAttemptMs = 0;

    // Announce online
    _mqttClient.publish(_lwtTopic, "online", true);

    // Subscribe to every tile topic
    for (int i = 0; i < Config::TILE_COUNT; i++) {
        _mqttClient.subscribe(Config::TILES[i].topic, /*qos=*/1);
        Serial.printf("[MQTT] Subscribed: %s\n", Config::TILES[i].topic);
    }

    return true;
}

void mqttLoop() {
    if (!_mqttClient.connected() && millis() >= _nextMqttAttemptMs) {
        mqttConnect();
    }
    _mqttClient.loop();
}

bool mqttConnected() {
    return _mqttClient.connected();
}

unsigned long mqttDataAgeMs() {
    return millis() - DisplayData::lastDataMs;
}
