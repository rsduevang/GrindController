#pragma once

#include <atomic>
#include <cstdint>
#include <esp_err.h>
#include <sdkconfig.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace grind {

#if CONFIG_IDF_TARGET_ESP32S3
constexpr bool controller = true;
constexpr int bootPin = 0;
constexpr char role[] = "s3";
constexpr char deviceName[] = "GrindControllerS3";
#elif CONFIG_IDF_TARGET_ESP32C3
constexpr bool controller = false;
constexpr int bootPin = 9;
constexpr char role[] = "c3";
constexpr char deviceName[] = "GrindControllerC3";
#else
#error Unsupported board
#endif

constexpr uint32_t settingsSchema = 1;
struct Settings {
    uint32_t schema = settingsSchema;
    char ssid[33]{};
    char password[64]{};
    char url[384]{};
    char ca[2048]{};
    uint8_t peer[6]{};
    uint8_t pmk[16]{};
    uint8_t lmk[16]{};
    bool paired = false;
    bool allowUpdate = true; // Display-free development firmware; v0.2 exposes this setting.
};

// Stored separately from Settings so existing Wi-Fi and pair keys survive upgrades.
struct AccessPoint {
    uint8_t address[6]{};
    uint8_t channel = 0;
};

extern std::atomic<bool> allowUpdate;
extern std::atomic<bool> updating;
extern SemaphoreHandle_t activationMutex;

esp_err_t startNetwork(const Settings& settings, const AccessPoint& preferred);
bool networkConnected();
bool currentAccessPoint(AccessPoint& accessPoint);
bool peerConnected();
void servicePeer();
bool synchronizeClock();
void startUpdate(const Settings& settings, const char* minimumVersion);
void forceMotorOff();

} // namespace grind
