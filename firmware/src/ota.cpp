#include "device.h"
#include "ota_policy.h"

#include <cstring>
#include <memory>
#include <new>
#include <esp_app_desc.h>
#include <esp_app_format.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_log.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#if !CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT || !CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
#error Signed OTA verification and bootloader rollback are mandatory
#endif

namespace grind {
namespace {

constexpr char tag[] = "ota";
constexpr size_t prefixSize = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t) + sizeof(esp_app_desc_t);
constexpr size_t bufferSize = 4096;
constexpr int64_t updateTimeoutUs = 180LL * 1000000;

struct UpdateRequest {
    Settings settings;
    char minimumVersion[32];
};

struct Transfer {
    esp_http_client_handle_t client = nullptr;
    esp_ota_handle_t ota = 0;
    bool writing = false;
    ~Transfer() {
        if (writing) esp_ota_abort(ota);
        if (client) esp_http_client_cleanup(client);
    }
};

bool readExactly(esp_http_client_handle_t client, uint8_t* output, size_t count, int64_t deadline) {
    while (count && allowUpdate.load() && esp_timer_get_time() < deadline) {
        const int received = esp_http_client_read(client, reinterpret_cast<char*>(output), count);
        if (received <= 0) return false;
        output += received;
        count -= received;
    }
    return count == 0;
}

bool checkImage(const uint8_t* prefix, const char* minimumVersion) {
    esp_image_header_t image{};
    esp_app_desc_t next{};
    std::memcpy(&image, prefix, sizeof(image));
    std::memcpy(&next, prefix + sizeof(image) + sizeof(esp_image_segment_header_t), sizeof(next));
#if CONFIG_IDF_TARGET_ESP32S3
    constexpr auto expectedChip = ESP_CHIP_ID_ESP32S3;
#else
    constexpr auto expectedChip = ESP_CHIP_ID_ESP32C3;
#endif
    if (image.magic != ESP_IMAGE_HEADER_MAGIC || image.chip_id != expectedChip ||
        next.magic_word != ESP_APP_DESC_MAGIC_WORD ||
        !std::memchr(next.project_name, '\0', sizeof(next.project_name)) ||
        !std::memchr(next.version, '\0', sizeof(next.version))) {
        ESP_LOGE(tag, "Wrong board or invalid app header");
        return false;
    }
    const esp_app_desc_t* current = esp_app_get_description();
    if (std::strcmp(next.project_name, current->project_name) != 0 ||
        !upgradeAllowed(next.version, current->version, minimumVersion,
                        next.secure_version, current->secure_version)) {
        ESP_LOGE(tag, "Wrong project, repeated version or prohibited downgrade");
        return false;
    }
    ESP_LOGI(tag, "Candidate version %s; signature still pending", next.version);
    return true;
}

bool download(const UpdateRequest& request) {
    if (!allowUpdate.load() || !networkConnected() || !validHttpsUrl(request.settings.url)) {
        ESP_LOGE(tag, "Update disabled, offline or HTTPS URL missing");
        return false;
    }
    if (!synchronizeClock()) {
        ESP_LOGE(tag, "TLS requires a valid clock");
        return false;
    }
    const esp_partition_t* target = esp_ota_get_next_update_partition(nullptr);
    if (!target || target == esp_ota_get_running_partition()) return false;

    esp_http_client_config_t config{};
    config.url = request.settings.url;
    config.transport_type = HTTP_TRANSPORT_OVER_SSL;
    config.timeout_ms = 10000;
    config.disable_auto_redirect = true;
    if (request.settings.ca[0]) config.cert_pem = request.settings.ca;
    else config.crt_bundle_attach = esp_crt_bundle_attach;

    Transfer transfer;
    transfer.client = esp_http_client_init(&config);
    if (!transfer.client || esp_http_client_open(transfer.client, 0) != ESP_OK) {
        ESP_LOGE(tag, "HTTPS connection or certificate validation failed");
        return false;
    }
    const int64_t length = esp_http_client_fetch_headers(transfer.client);
    if (esp_http_client_get_status_code(transfer.client) != 200 ||
        esp_http_client_is_chunked_response(transfer.client) ||
        length < static_cast<int64_t>(prefixSize) || length > target->size) {
        ESP_LOGE(tag, "Expected direct HTTP 200 and a firmware image fitting the inactive slot");
        return false;
    }

    const int64_t deadline = esp_timer_get_time() + updateTimeoutUs;
    std::unique_ptr<uint8_t[]> buffer(new (std::nothrow) uint8_t[bufferSize]);
    if (!buffer || !readExactly(transfer.client, buffer.get(), prefixSize, deadline) ||
        !checkImage(buffer.get(), request.minimumVersion)) return false;
    if (!allowUpdate.load()) return false;

    esp_err_t error = esp_ota_begin(target, length, &transfer.ota);
    if (error != ESP_OK) {
        ESP_LOGE(tag, "Cannot begin inactive-slot write: %s", esp_err_to_name(error));
        return false;
    }
    transfer.writing = true;
    if (esp_ota_write(transfer.ota, buffer.get(), prefixSize) != ESP_OK) return false;

    size_t written = prefixSize;
    unsigned nextProgress = 10;
    while (written < static_cast<size_t>(length)) {
        if (!allowUpdate.load() || !networkConnected() || esp_timer_get_time() >= deadline) {
            ESP_LOGE(tag, "Update cancelled or timed out");
            return false;
        }
        const size_t remaining = static_cast<size_t>(length) - written;
        const size_t chunk = remaining < bufferSize ? remaining : bufferSize;
        if (!readExactly(transfer.client, buffer.get(), chunk, deadline) ||
            esp_ota_write(transfer.ota, buffer.get(), chunk) != ESP_OK) {
            ESP_LOGE(tag, "Incomplete transfer or flash write failure");
            return false;
        }
        written += chunk;
        const unsigned progress = written * 100 / static_cast<size_t>(length);
        if (progress >= nextProgress) {
            ESP_LOGI(tag, "Download %u%%", progress);
            nextProgress = (progress / 10 + 1) * 10;
        }
    }
    if (!allowUpdate.load() || !esp_http_client_is_complete_data_received(transfer.client)) return false;

    // esp_ota_end validates the complete image and its trusted Secure Boot v2 signature.
    error = esp_ota_end(transfer.ota);
    transfer.writing = false;
    if (error != ESP_OK) {
        ESP_LOGE(tag, "Image/signature verification rejected: %s", esp_err_to_name(error));
        return false;
    }
    xSemaphoreTake(activationMutex, portMAX_DELAY);
    const bool authorized = allowUpdate.load();
    error = authorized ? esp_ota_set_boot_partition(target) : ESP_ERR_INVALID_STATE;
    xSemaphoreGive(activationMutex);
    if (error != ESP_OK) {
        ESP_LOGE(tag, "Activation rejected: %s", esp_err_to_name(error));
        return false;
    }
    ESP_LOGI(tag, "Signed image verified; rebooting for rollback-protected self-test");
    return true;
}

void updateTask(void* argument) {
    auto* request = static_cast<UpdateRequest*>(argument);
    forceMotorOff();
    const bool success = download(*request);
    // The configuration copy includes Wi-Fi credentials.
    volatile uint8_t* secret = reinterpret_cast<volatile uint8_t*>(request);
    for (size_t index = 0; index < sizeof(*request); ++index) secret[index] = 0;
    delete request;
    if (success) {
        vTaskDelay(pdMS_TO_TICKS(700));
        esp_restart();
    }
    ESP_LOGW(tag, "Update failed or cancelled; running firmware retained");
    updating = false;
    vTaskDelete(nullptr);
}

} // namespace

void startUpdate(const Settings& settings, const char* minimumVersion) {
    if (!allowUpdate.load()) {
        ESP_LOGW(tag, "Allow Firmware Update is No");
        return;
    }
    if (updating.exchange(true)) return;
    auto* request = new (std::nothrow) UpdateRequest{};
    if (!request) {
        updating = false;
        return;
    }
    request->settings = settings;
    std::strncpy(request->minimumVersion, minimumVersion, sizeof(request->minimumVersion) - 1);
    if (xTaskCreate(updateTask, "firmware_update", 12288, request, 5, nullptr) != pdPASS) {
        std::memset(request->settings.password, 0, sizeof(request->settings.password));
        delete request;
        updating = false;
        ESP_LOGE(tag, "Cannot start update task");
    }
}

} // namespace grind
