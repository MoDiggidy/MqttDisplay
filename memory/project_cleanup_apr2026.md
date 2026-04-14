---
name: Cleanup Session Apr 2026
description: All code fixes applied in the April 2026 uptime/efficiency cleanup session
type: project
---

All fixes applied 2026-04-14. Code now compiles and includes uptime hardening.

**Why:** Prior code had a compile error (missing function), stale hardware comments, unused dependency, and several uptime/efficiency issues.

**Fixes applied:**
1. Removed `initWiFiHardware()` call in `main.cpp` — leftover from old AirLift co-processor hardware, function never existed in ESP32-S3 codebase (compile error)
2. Updated `main.cpp` header comment to reflect actual hardware (ESP32-S3, not RP2040+AirLift)
3. (Skipped by user) NTPClient library still in platformio.ini but unused — `wifiComs.h` uses native ESP32 SNTP (`configTzTime`/`getLocalTime`)
4. Added hardware watchdog: `esp_task_wdt_init(60, true)` in setup; `esp_task_wdt_reset()` before each `displayRender()` and at end of loop
5. Added stale-data reboot: `DisplayData::lastDataMs` tracks last MQTT receive; `esp_restart()` if > 2 h with no data
6. Replaced `delay(10)` with `yield()` — was RP2040 USB-stack comment, irrelevant on ESP32-S3
7. Cached LWT topic: `_lwtTopic[64]` filled once via `snprintf` in `mqttSetup()`, replacing per-call `String` heap allocation
8. Fixed MQTT callback String construction: `String msg((char*)payload, length)` instead of char-by-char append
9. Changed `_refreshCount` from `uint8_t` to `uint16_t` in `displayMgr.h`
10. Removed `#ifndef WIFICOMS_IMPL` guard and `extern` declarations from `wifiComs.h`; replaced with C++17 `inline` variables
11. Gated `mqttLoop()` reconnect attempt with backoff check; added `mqttDataAgeMs()` public function

**How to apply:** All changes are already in the codebase. No further action needed.
