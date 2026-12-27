#pragma once

#include <atomic>
#include <cstdint>
#include <esp_err.h>
#include <sdkconfig.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <cstddef>
#include <initializer_list>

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
    bool allowUpdate = false; // New installs start disabled; existing persisted permission is retained.
};

// Stored separately from Settings so existing Wi-Fi and pair keys survive upgrades.
struct AccessPoint {
    uint8_t address[6]{};
    uint8_t channel = 0;
};

constexpr uint16_t linkProtocol = 2;
inline void eraseSecret(void* memory, size_t count) {
    auto* bytes = static_cast<volatile uint8_t*>(memory);
    while (count--) *bytes++ = 0;
}
struct PeerStatus {
    char version[32]{};
    char target[32]{};
    char ssid[33]{};
    char ip[16]{};
    AccessPoint accessPoint{};
    uint32_t boot = 0;
    bool healthy = false;
    bool wifi = false;
    bool allowed = false;
    bool busy = false;
};

struct WifiRequest {
    char ssid[33]{};
    char password[64]{};
    AccessPoint accessPoint{};
    uint32_t id = 0;
};

extern std::atomic<bool> allowUpdate;
extern std::atomic<bool> updating;
extern SemaphoreHandle_t activationMutex;
extern std::atomic<bool> healthyBoot;
extern std::atomic<unsigned> updateProgress;

Settings settingsSnapshot();
bool commitWifi(const WifiRequest& request);
bool setUpdatePermission(bool enabled);
void setUpdateTarget(const char* version);
void updateTarget(char* output, size_t capacity);
bool persistTrial(const char* version);
void failedRelease(char* output, size_t capacity);
bool peerSnapshot(PeerStatus& status);
void networkIdentity(char* ssid, size_t ssidCapacity, char* ip, size_t ipCapacity);
bool queueWifi(const WifiRequest& request);
bool queueNetworkReset();
void serviceWifiSetup();
bool wifiSetupBusy();
const char* wifiSetupState();
bool setupHotspot();
void openSetupHotspot();
void serviceSetupHotspot(const char* password);
void serviceAutomaticUpdate(const Settings& settings, const char* minimumVersion);
void initializeAutomaticUpdate();
const char* otaState();
bool updateScreenActive();
esp_err_t startOwnerInterface();
void serviceOwnerInterface();
void ownerCredentials();
void startDisplay();
void serviceDisplay();
const char* displayFontName();
bool displayFontPreview();
bool configureDisplay(const char* name, bool preview);
void cancelDisplayPreview();
const char* ownerPassword();
const char* setupPassword();
const char* hotspotPassword();
const char* ownerCertificate();

esp_err_t startNetwork(const Settings& settings, const AccessPoint& preferred);
bool networkConnected();
bool currentAccessPoint(AccessPoint& accessPoint);
bool peerConnected();
void servicePeer();
bool synchronizeClock();
void startUpdate(const Settings& settings, const char* minimumVersion);
void forceMotorOff();

} // namespace grind
