#include "device.h"
#include "ui.h"
#include "ota_policy.h"
#include "../../diagnostics/src/checks.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sys/time.h>
#include <cJSON.h>
#include <driver/gpio.h>
#include <driver/usb_serial_jtag.h>
#include <driver/usb_serial_jtag_vfs.h>
#include <esp_app_desc.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_mac.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs.h>
#include <nvs_flash.h>
#if CONFIG_IDF_TARGET_ESP32S3
#include <esp_psram.h>
#endif

namespace grind {

std::atomic<bool> allowUpdate{true};
std::atomic<bool> updating{false};
std::atomic<bool> healthyBoot{false};
std::atomic<unsigned> updateProgress{0};
SemaphoreHandle_t activationMutex = nullptr;

void forceMotorOff() {
#if CONFIG_IDF_TARGET_ESP32S3
    gpio_set_level(GPIO_NUM_14, 0);
    gpio_set_direction(GPIO_NUM_14, GPIO_MODE_OUTPUT);
    gpio_set_pull_mode(GPIO_NUM_14, GPIO_PULLDOWN_ONLY);
#endif
}

namespace {

constexpr char tag[] = "grind";
constexpr int64_t provisionDurationUs = 180LL * 1000000;
constexpr int64_t updateHoldUs = 2000000;
constexpr int64_t provisionHoldUs = 6000000;
Settings settings;
AccessPoint preferredAccessPoint;
nvs_handle_t storage;
SemaphoreHandle_t settingsMutex = nullptr;
char targetVersion[32]{};
char blockedVersion[32]{};
char minimumVersion[32] = "0.0.0";
char serialLine[4096];
size_t serialLength = 0;
bool discardLine = false, operating = false;
int64_t provisionUntil = 0, pressedAt = 0;

void wipe(void* data, size_t count) {
    auto* bytes = static_cast<volatile uint8_t*>(data);
    while (count--) *bytes++ = 0;
}

bool validSettings(const Settings& value) {
    return value.schema == settingsSchema &&
           std::memchr(value.ssid, '\0', sizeof(value.ssid)) &&
           std::memchr(value.password, '\0', sizeof(value.password)) &&
           std::memchr(value.url, '\0', sizeof(value.url)) &&
           std::memchr(value.ca, '\0', sizeof(value.ca)) &&
           (!value.url[0] || validHttpsUrl(value.url));
}

esp_err_t loadSettings() {
    esp_err_t error = nvs_flash_init();
    if (error != ESP_OK) return error; // Never erase calibration/settings automatically.
    if ((error = nvs_open("grind_ota", NVS_READWRITE, &storage)) != ESP_OK) return error;
    size_t size = sizeof(settings);
    error = nvs_get_blob(storage, "settings", &settings, &size);
    if (error == ESP_ERR_NVS_NOT_FOUND) settings = Settings{};
    else if (error != ESP_OK || size != sizeof(settings) || !validSettings(settings)) return ESP_ERR_INVALID_STATE;
    size = sizeof(preferredAccessPoint);
    error = nvs_get_blob(storage, "wifi_ap", &preferredAccessPoint, &size);
    if (error == ESP_ERR_NVS_NOT_FOUND) preferredAccessPoint = AccessPoint{};
    else if (error != ESP_OK || size != sizeof(preferredAccessPoint) ||
             preferredAccessPoint.channel < 1 || preferredAccessPoint.channel > 13 ||
             (preferredAccessPoint.address[0] & 1)) {
        ESP_LOGW(tag, "Invalid preferred access point; falling back to automatic selection");
        preferredAccessPoint = AccessPoint{};
    }
    WifiRequest network{};
    size = sizeof(network);
    error = nvs_get_blob(storage, "wifi_state", &network, &size);
    if (error == ESP_OK) {
        if (size != sizeof(network) || !std::memchr(network.ssid, 0, sizeof(network.ssid)) ||
            !std::memchr(network.password, 0, sizeof(network.password)) || network.accessPoint.channel > 13 ||
            (network.accessPoint.channel && (network.accessPoint.address[0] & 1))) return ESP_ERR_INVALID_STATE;
        std::memcpy(settings.ssid, network.ssid, sizeof(settings.ssid));
        std::memcpy(settings.password, network.password, sizeof(settings.password));
        preferredAccessPoint = network.accessPoint;
        wipe(&network, sizeof(network));
    } else if (error != ESP_ERR_NVS_NOT_FOUND) return error;
    size = sizeof(minimumVersion);
    error = nvs_get_str(storage, "version_floor", minimumVersion, &size);
    if (error == ESP_ERR_NVS_NOT_FOUND) std::strcpy(minimumVersion, "0.0.0");
    else if (error != ESP_OK) return error;
    Version version;
    if (!parseVersion(minimumVersion, version)) return ESP_ERR_INVALID_STATE;
    allowUpdate = settings.allowUpdate;
    size = sizeof(blockedVersion);
    if (nvs_get_str(storage, "failed_release", blockedVersion, &size) != ESP_OK) blockedVersion[0] = 0;
    char trial[32]{};
    size = sizeof(trial);
    if (nvs_get_str(storage, "trial_release", trial, &size) == ESP_OK &&
        std::strcmp(trial, esp_app_get_description()->version) != 0) {
        std::strncpy(blockedVersion, trial, sizeof(blockedVersion) - 1);
        nvs_set_str(storage, "failed_release", blockedVersion);
        nvs_erase_key(storage, "trial_release");
        nvs_commit(storage);
    }
    return ESP_OK;
}

bool saveSettings(const Settings& value) {
    return nvs_set_blob(storage, "settings", &value, sizeof(value)) == ESP_OK &&
           nvs_commit(storage) == ESP_OK;
}

bool testRam(size_t bytes, uint32_t capabilities) {
    auto* data = static_cast<uint32_t*>(heap_caps_malloc(bytes, capabilities | MALLOC_CAP_8BIT));
    const bool success = diag::memoryTest(data, bytes / sizeof(uint32_t));
    free(data);
    return success;
}

bool localSelfTest() {
    if (!heap_caps_check_integrity_all(true) || !testRam(16384, MALLOC_CAP_INTERNAL)) return false;
#if CONFIG_IDF_TARGET_ESP32S3
    if (esp_psram_get_size() < 7 * 1024 * 1024 || !testRam(256 * 1024, MALLOC_CAP_SPIRAM)) return false;
#endif
    return true;
}

void report() {
    const auto* app = esp_app_get_description();
    const auto* partition = esp_ota_get_running_partition();
    AccessPoint actual{};
    currentAccessPoint(actual);
    ESP_LOGI(tag, "STATUS board=%s version=%s slot=%s wifi=%s peer=%s allow_ota=%s updating=%s provision=%s name=%s ap_channel=%u ap_bssid=%02x:%02x:%02x:%02x:%02x:%02x update_screen=%s",
             role, app->version, partition ? partition->label : "unknown",
             networkConnected() ? "online" : "offline", peerConnected() ? "online" : "offline",
             allowUpdate.load() ? "yes" : "no", updating.load() ? "yes" : "no",
             esp_timer_get_time() < provisionUntil ? "open" : "closed", deviceName, actual.channel,
             actual.address[0], actual.address[1], actual.address[2], actual.address[3], actual.address[4], actual.address[5], updateScreenActive() ? "yes" : "no");
}

bool readText(cJSON* root, const char* field, char* output, size_t capacity, bool optional = false) {
    cJSON* item = cJSON_GetObjectItemCaseSensitive(root, field);
    if (!item && optional) { output[0] = '\0'; return true; }
    if (!cJSON_IsString(item) || !item->valuestring || std::strlen(item->valuestring) >= capacity) return false;
    std::strcpy(output, item->valuestring);
    return true;
}

int digit(char character) {
    if (character >= '0' && character <= '9') return character - '0';
    if (character >= 'a' && character <= 'f') return character - 'a' + 10;
    if (character >= 'A' && character <= 'F') return character - 'A' + 10;
    return -1;
}

bool readHex(cJSON* root, const char* field, uint8_t* output, size_t count) {
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(root, field);
    if (!cJSON_IsString(item) || std::strlen(item->valuestring) != count * 2) return false;
    bool nonzero = false;
    for (size_t index = 0; index < count; ++index) {
        const int high = digit(item->valuestring[index * 2]);
        const int low = digit(item->valuestring[index * 2 + 1]);
        if (high < 0 || low < 0) return false;
        output[index] = static_cast<uint8_t>((high << 4) | low);
        nonzero |= output[index] != 0;
    }
    return nonzero;
}

bool provision(cJSON* root) {
    Settings candidate;
    const cJSON* permission = cJSON_GetObjectItemCaseSensitive(root, "allow_ota");
    if (!cJSON_IsBool(permission) ||
        !readText(root, "ssid", candidate.ssid, sizeof(candidate.ssid)) ||
        !readText(root, "password", candidate.password, sizeof(candidate.password)) ||
        !readText(root, "url", candidate.url, sizeof(candidate.url)) ||
        !readText(root, "ca", candidate.ca, sizeof(candidate.ca), true) ||
        !candidate.ssid[0] || std::strlen(candidate.password) < 8 || !validHttpsUrl(candidate.url)) {
        wipe(&candidate, sizeof(candidate));
        return false;
    }
    candidate.allowUpdate = cJSON_IsTrue(permission);
    if (cJSON_HasObjectItem(root, "peer")) {
        candidate.paired = readHex(root, "peer", candidate.peer, sizeof(candidate.peer)) &&
                           readHex(root, "pmk", candidate.pmk, sizeof(candidate.pmk)) &&
                           readHex(root, "lmk", candidate.lmk, sizeof(candidate.lmk)) &&
                           !(candidate.peer[0] & 1);
        if (!candidate.paired) { wipe(&candidate, sizeof(candidate)); return false; }
    }
    const esp_err_t erased = nvs_erase_key(storage, "wifi_ap");
    const esp_err_t networkErased = nvs_erase_key(storage, "wifi_state");
    const bool saved = (erased == ESP_OK || erased == ESP_ERR_NVS_NOT_FOUND) &&
                       (networkErased == ESP_OK || networkErased == ESP_ERR_NVS_NOT_FOUND) && saveSettings(candidate);
    wipe(&candidate, sizeof(candidate));
    if (!saved) return false;
    auto* time = cJSON_GetObjectItemCaseSensitive(root, "time");
    if (cJSON_IsNumber(time) && time->valuedouble >= 1735689600 && time->valuedouble < 4102444800.0) {
        timeval now{static_cast<time_t>(time->valuedouble), 0};
        settimeofday(&now, nullptr);
    }
    return true;
}

bool saveAccessPoint(cJSON* root) {
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "automatic"))) {
        const esp_err_t error = nvs_erase_key(storage, "wifi_ap");
        return (error == ESP_OK || error == ESP_ERR_NVS_NOT_FOUND) && nvs_commit(storage) == ESP_OK;
    }
    AccessPoint candidate{};
    const auto* channel = cJSON_GetObjectItemCaseSensitive(root, "channel");
    if (!cJSON_IsNumber(channel) || channel->valuedouble != channel->valueint ||
        channel->valueint < 1 || channel->valueint > 13 ||
        !readHex(root, "bssid", candidate.address, sizeof(candidate.address)) || (candidate.address[0] & 1)) return false;
    candidate.channel = static_cast<uint8_t>(channel->valueint);
    return nvs_set_blob(storage, "wifi_ap", &candidate, sizeof(candidate)) == ESP_OK && nvs_commit(storage) == ESP_OK;
}

void processLine() {
    if (std::strcmp(serialLine, "status") == 0) { report(); return; }
    if (std::strcmp(serialLine, "encoder") == 0) { traceEncoder(); return; }
    if (std::strcmp(serialLine, "owner") == 0) { ownerCredentials(); return; }
    if (!operating || esp_timer_get_time() >= provisionUntil) {
        ESP_LOGW(tag, "Physical provisioning window required");
        return;
    }
    cJSON* root = cJSON_Parse(serialLine);
    if (!cJSON_IsObject(root)) { cJSON_Delete(root); return; }
    const auto* action = cJSON_GetObjectItemCaseSensitive(root, "action");
    bool reboot = false;
    if (cJSON_IsString(action) && std::strcmp(action->valuestring, "provision") == 0 && !updating.load()) {
        reboot = provision(root);
        ESP_LOGI(tag, "%s", reboot ? "CONFIG_SAVED" : "CONFIG_REJECTED");
    } else if (cJSON_IsString(action) && std::strcmp(action->valuestring, "access_point") == 0 && !updating.load()) {
        reboot = saveAccessPoint(root);
        ESP_LOGI(tag, "%s", reboot ? "ACCESS_POINT_SAVED" : "ACCESS_POINT_REJECTED");
    } else if (cJSON_IsString(action) && std::strcmp(action->valuestring, "allow") == 0) {
        const auto* value = cJSON_GetObjectItemCaseSensitive(root, "value");
        if (cJSON_IsBool(value)) {
            // Disable immediately so a concurrent download cannot activate after revocation.
            const bool enabled = cJSON_IsTrue(value);
            xSemaphoreTake(activationMutex, portMAX_DELAY);
            if (!enabled) allowUpdate = false;
            const bool previous = settings.allowUpdate;
            settings.allowUpdate = enabled;
            if (saveSettings(settings)) {
                allowUpdate = enabled;
                ESP_LOGI(tag, "PERMISSION_SAVED %s", enabled ? "yes" : "no");
            } else {
                settings.allowUpdate = previous;
                allowUpdate = false;
                ESP_LOGE(tag, "PERMISSION_SAVE_FAILED");
            }
            xSemaphoreGive(activationMutex);
        }
    }
    for (const char* name : {"password", "pmk", "lmk"}) {
        cJSON* item = cJSON_GetObjectItemCaseSensitive(root, name);
        if (cJSON_IsString(item)) wipe(item->valuestring, std::strlen(item->valuestring));
    }
    cJSON_Delete(root);
    if (reboot) {
        wipe(serialLine, sizeof(serialLine));
        vTaskDelay(pdMS_TO_TICKS(700));
        esp_restart();
    }
}

void serviceSerial() {
    uint8_t bytes[128];
    const int count = usb_serial_jtag_read_bytes(bytes, sizeof(bytes), 0);
    for (int index = 0; index < count; ++index) {
        const char current = static_cast<char>(bytes[index]);
        if (current == '\n') {
            if (!discardLine) {
                serialLine[serialLength] = '\0';
                processLine();
            }
            wipe(serialLine, sizeof(serialLine));
            serialLength = 0;
            discardLine = false;
        } else if (current != '\r' && !discardLine) {
            if (serialLength + 1 < sizeof(serialLine)) serialLine[serialLength++] = current;
            else discardLine = true;
        }
    }
    wipe(bytes, sizeof(bytes));
}

void serviceButton(int64_t now) {
    const bool down = gpio_get_level(static_cast<gpio_num_t>(bootPin)) == 0;
    if (down && !pressedAt) pressedAt = now;
    if (down || !pressedAt) return;
    const int64_t duration = now - pressedAt;
    pressedAt = 0;
    if (!operating) return;
    if (duration >= provisionHoldUs) {
        provisionUntil = now + provisionDurationUs;
        ESP_LOGI(tag, "CONFIG_WINDOW_OPEN (180s)");
    } else if (duration >= updateHoldUs) {
        provisionUntil = 0;
        ESP_LOGI(tag, "Physical OTA request");
        startUpdate(settings, minimumVersion);
    }
}

bool validatePending(bool healthy) {
    const auto* running = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    if (!running || esp_ota_get_state_partition(running, &state) != ESP_OK || state != ESP_OTA_IMG_PENDING_VERIFY) {
        return healthy;
    }
    ESP_LOGI(tag, "OTA_PENDING_VERIFY");
    const int64_t deadline = esp_timer_get_time() + 90000000;
    while (healthy && esp_timer_get_time() < deadline) {
        servicePeer();
        if (networkConnected() && (!settings.paired || peerConnected())) break;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    healthy = healthy && networkConnected() && (!settings.paired || peerConnected());
    if (!healthy) {
        ESP_LOGE(tag, "OTA_SELF_TEST_FAILED; rolling back");
        esp_ota_mark_app_invalid_rollback_and_reboot();
        return false;
    }
    if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return false;
    std::strncpy(minimumVersion, esp_app_get_description()->version, sizeof(minimumVersion) - 1);
    if (nvs_set_str(storage, "version_floor", minimumVersion) != ESP_OK || nvs_commit(storage) != ESP_OK) {
        ESP_LOGE(tag, "Cannot store version floor; rolling back");
        esp_ota_mark_app_invalid_rollback_and_reboot();
        return false;
    }
    nvs_erase_key(storage, "trial_release");
    nvs_commit(storage);
    ESP_LOGI(tag, "OTA_SELF_TEST_PASS; image marked valid");
    return true;
}

} // namespace

Settings settingsSnapshot() {
    xSemaphoreTake(settingsMutex, portMAX_DELAY);
    Settings copy = settings;
    xSemaphoreGive(settingsMutex);
    return copy;
}

bool commitWifi(const WifiRequest& request) {
    xSemaphoreTake(settingsMutex, portMAX_DELAY);
    Settings next = settings;
    std::memcpy(next.ssid, request.ssid, sizeof(next.ssid));
    std::memcpy(next.password, request.password, sizeof(next.password));
    // One journalled NVS record commits the SSID, password and AP together.
    // Other settings and the per-installation pair keys keep their existing layout.
    bool saved = nvs_set_blob(storage, "wifi_state", &request, sizeof(request)) == ESP_OK && nvs_commit(storage) == ESP_OK;
    if (saved) { settings = next; preferredAccessPoint = request.accessPoint; }
    std::memset(next.password, 0, sizeof(next.password));
    xSemaphoreGive(settingsMutex);
    return saved;
}

bool setUpdatePermission(bool enabled) {
    xSemaphoreTake(activationMutex, portMAX_DELAY);
    xSemaphoreTake(settingsMutex, portMAX_DELAY);
    const bool previous = settings.allowUpdate;
    if (!enabled) allowUpdate = false;
    settings.allowUpdate = enabled;
    bool saved = saveSettings(settings);
    if (!saved) settings.allowUpdate = previous;
    allowUpdate = saved && enabled;
    xSemaphoreGive(settingsMutex);
    xSemaphoreGive(activationMutex);
    return saved;
}

void setUpdateTarget(const char* version) {
    xSemaphoreTake(settingsMutex, portMAX_DELAY);
    std::snprintf(targetVersion, sizeof(targetVersion), "%s", version);
    xSemaphoreGive(settingsMutex);
}

void updateTarget(char* output, size_t capacity) {
    xSemaphoreTake(settingsMutex, portMAX_DELAY);
    std::snprintf(output, capacity, "%s", targetVersion);
    xSemaphoreGive(settingsMutex);
}

bool persistTrial(const char* version) {
    xSemaphoreTake(settingsMutex, portMAX_DELAY);
    bool saved = nvs_set_str(storage, "trial_release", version) == ESP_OK && nvs_commit(storage) == ESP_OK;
    xSemaphoreGive(settingsMutex);
    return saved;
}

void failedRelease(char* output, size_t capacity) {
    xSemaphoreTake(settingsMutex, portMAX_DELAY);
    std::snprintf(output, capacity, "%s", blockedVersion);
    xSemaphoreGive(settingsMutex);
}

} // namespace grind

extern "C" void app_main() {
    using namespace grind;
    forceMotorOff();
    activationMutex = xSemaphoreCreateMutex();
    settingsMutex = xSemaphoreCreateMutex();
    gpio_config_t button{};
    button.pin_bit_mask = 1ULL << bootPin;
    button.mode = GPIO_MODE_INPUT;
    button.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&button);
    usb_serial_jtag_driver_config_t usb = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    usb.rx_buffer_size = sizeof(serialLine);
    usb.tx_buffer_size = 1024;
    const bool serialReady = usb_serial_jtag_driver_install(&usb) == ESP_OK;
    if (serialReady) usb_serial_jtag_vfs_use_driver();
    ESP_LOGI(tag, "Controller startup, USB console %s", serialReady ? "ready" : "failed");
    esp_err_t error = loadSettings();
    bool healthy = activationMutex && settingsMutex && serialReady && error == ESP_OK && localSelfTest();
    if (healthy) {
        error = startNetwork(settings, preferredAccessPoint);
        healthy = error == ESP_OK;
    }
    ESP_LOGI(tag, "SELF_TEST %s", healthy ? "PASS" : "FAIL");
    operating = validatePending(healthy);
    healthyBoot = operating;
    initializeAutomaticUpdate();
    if (operating && controller) {
        startDisplay();
        startMenu();
        if (startOwnerInterface() != ESP_OK) ESP_LOGE(tag, "Owner HTTPS interface could not start");
    }
    uint8_t mac[6]{};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    ESP_LOGI(tag, "GrindController %s %s, MAC %02x:%02x:%02x:%02x:%02x:%02x", role,
             esp_app_get_description()->version, mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    ESP_LOGI(tag, "Automatic OTA enabled when permission is Yes; physical buttons are optional recovery controls");
    int64_t nextReport = 0;
    while (true) {
        const int64_t now = esp_timer_get_time();
        forceMotorOff();
        if (serialReady) serviceSerial();
        serviceButton(now);
        servicePeer();
        if (operating) {
            serviceWifiSetup();
            if (controller) { serviceMenu(); serviceOwnerInterface(); serviceDisplay(); }
            serviceAutomaticUpdate(settingsSnapshot(), minimumVersion);
        }
        if (now >= nextReport) { report(); nextReport = now + 5000000; }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
