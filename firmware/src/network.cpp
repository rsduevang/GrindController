#include "device.h"

#include <cstring>
#include <ctime>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_netif_sntp.h>
#include <esp_now.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

namespace grind {
namespace {

constexpr char tag[] = "network";
constexpr uint32_t heartbeatProtocol = 0x47434f01;
constexpr uint8_t ping = 1, pong = 2;
struct Heartbeat {
    uint32_t protocol, session, sequence;
    uint8_t kind, reserved[3];
};
static_assert(sizeof(Heartbeat) == 16);

std::atomic<bool> connected{false};
std::atomic<bool> reconnect{false};
std::atomic<unsigned> disconnectReason{0};
std::atomic<uint32_t> lastPeerMs{0};
bool configured = false, paired = false, sntpStarted = false;
const Settings* peerSettings = nullptr;
bool peerInitializationAttempted = false;
uint8_t peerMac[6]{};
QueueHandle_t incoming = nullptr;
uint32_t session = 0, sequence = 0, remoteSession = 0, remoteSequence = 0;
uint64_t lastTransmitUs = 0;
uint64_t nextConnectionUs = 0;
unsigned authTimeouts = 0;
int8_t defaultTxPower = 78;

void onEvent(void*, esp_event_base_t base, int32_t id, void* data) {
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START && configured) {
        reconnect = true;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) {
        const auto* event = static_cast<const wifi_event_sta_connected_t*>(data);
        ESP_LOGI(tag, "Wi-Fi associated: channel %u, auth mode %u", event->channel, event->authmode);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const auto* event = static_cast<const wifi_event_sta_disconnected_t*>(data);
        connected = false;
        lastPeerMs = 0;
        disconnectReason = event->reason;
        ESP_LOGW(tag, "Wi-Fi disconnected: reason %u, RSSI %d, AP %02x:%02x:%02x:%02x:%02x:%02x",
                 event->reason, event->rssi, event->bssid[0], event->bssid[1], event->bssid[2],
                 event->bssid[3], event->bssid[4], event->bssid[5]);
        reconnect = configured;
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        connected = true;
        ESP_LOGI(tag, "Wi-Fi connected");
    }
}

void receive(const esp_now_recv_info_t* info, const uint8_t* data, int length) {
    if (!info || length != sizeof(Heartbeat) || !incoming ||
        std::memcmp(info->src_addr, peerMac, sizeof(peerMac)) != 0) return;
    Heartbeat frame;
    std::memcpy(&frame, data, sizeof(frame));
    if (frame.protocol == heartbeatProtocol && frame.sequence &&
        !frame.reserved[0] && !frame.reserved[1] && !frame.reserved[2]) {
        xQueueSend(incoming, &frame, 0);
    }
}

esp_err_t initializePeer(const Settings& settings) {
    if (!settings.paired) return ESP_OK;
    std::memcpy(peerMac, settings.peer, sizeof(peerMac));
    incoming = xQueueCreate(8, sizeof(Heartbeat));
    if (!incoming) return ESP_ERR_NO_MEM;
    esp_err_t error = esp_now_init();
    if (error != ESP_OK) return error;
    if ((error = esp_now_set_pmk(settings.pmk)) != ESP_OK) return error;
    esp_now_peer_info_t peer{};
    std::memcpy(peer.peer_addr, settings.peer, sizeof(peer.peer_addr));
    std::memcpy(peer.lmk, settings.lmk, sizeof(peer.lmk));
    peer.channel = 0; // Follow the current station channel.
    peer.ifidx = WIFI_IF_STA;
    peer.encrypt = true;
    if ((error = esp_now_add_peer(&peer)) != ESP_OK) return error;
    if ((error = esp_now_register_recv_cb(receive)) != ESP_OK) return error;
    session = esp_random();
    paired = true;
    return ESP_OK;
}

} // namespace

esp_err_t startNetwork(const Settings& settings, const AccessPoint& preferred) {
    configured = settings.ssid[0] != '\0';
    peerSettings = &settings; // Main settings persist for the lifetime of this boot.
    esp_err_t error = esp_netif_init();
    if (error != ESP_OK) return error;
    if ((error = esp_event_loop_create_default()) != ESP_OK) return error;
    esp_netif_t* station = esp_netif_create_default_wifi_sta();
    if (!station) return ESP_ERR_NO_MEM;
    if ((error = esp_netif_set_hostname(station, deviceName)) != ESP_OK) return error;
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    if ((error = esp_wifi_init(&init)) != ESP_OK) return error;
    if ((error = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, onEvent, nullptr)) != ESP_OK) return error;
    if ((error = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, onEvent, nullptr)) != ESP_OK) return error;
    if ((error = esp_wifi_set_storage(WIFI_STORAGE_RAM)) != ESP_OK) return error;
    if ((error = esp_wifi_set_mode(WIFI_MODE_STA)) != ESP_OK) return error;
    if (configured) {
        wifi_config_t connection{};
        std::memcpy(connection.sta.ssid, settings.ssid, std::strlen(settings.ssid));
        std::memcpy(connection.sta.password, settings.password, std::strlen(settings.password));
        connection.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
        connection.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
        if (preferred.channel) {
            connection.sta.bssid_set = true;
            std::memcpy(connection.sta.bssid, preferred.address, sizeof(preferred.address));
            connection.sta.channel = preferred.channel;
        }
        connection.sta.threshold.rssi = -90;
        connection.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
        connection.sta.pmf_cfg.capable = true;
        if ((error = esp_wifi_set_config(WIFI_IF_STA, &connection)) != ESP_OK) return error;
    }
    if ((error = esp_wifi_start()) != ESP_OK) return error;
    if ((error = esp_wifi_set_ps(WIFI_PS_NONE)) != ESP_OK) return error;
    esp_wifi_get_max_tx_power(&defaultTxPower);
    return ESP_OK;
}

bool networkConnected() { return connected.load(); }

bool currentAccessPoint(AccessPoint& accessPoint) {
    wifi_ap_record_t record{};
    if (!networkConnected() || esp_wifi_sta_get_ap_info(&record) != ESP_OK) return false;
    std::memcpy(accessPoint.address, record.bssid, sizeof(accessPoint.address));
    accessPoint.channel = record.primary;
    return true;
}

bool peerConnected() {
    const uint32_t last = lastPeerMs.load();
    return last != 0 && static_cast<uint32_t>(esp_timer_get_time() / 1000) - last < 3500;
}

void servicePeer() {
    const uint64_t now = esp_timer_get_time();
    if (!networkConnected()) {
        if (configured && reconnect.load() && now >= nextConnectionUs) {
            reconnect = false;
            nextConnectionUs = now + 3000000;
            // Some compact C3 boards struggle to transmit authentication frames
            // at their default output power. Try a reduced legal power after
            // repeated unanswered requests, then restore the original setting.
            if (!controller && disconnectReason.load() == WIFI_REASON_AUTH_EXPIRE) {
                ++authTimeouts;
                if (authTimeouts == 3 && defaultTxPower > 44) {
                    if (esp_wifi_set_max_tx_power(44) == ESP_OK) ESP_LOGW(tag, "Retrying C3 Wi-Fi at reduced transmit power");
                } else if (authTimeouts == 6) {
                    esp_wifi_set_max_tx_power(defaultTxPower);
                    authTimeouts = 0;
                }
            }
            if (esp_wifi_connect() != ESP_OK) reconnect = true;
        }
        return;
    }
    authTimeouts = 0;
    if (!peerInitializationAttempted && peerSettings && peerSettings->paired) {
        peerInitializationAttempted = true;
        const esp_err_t error = initializePeer(*peerSettings);
        if (error != ESP_OK) ESP_LOGE(tag, "Encrypted peer initialization failed: %s", esp_err_to_name(error));
    }
    if (!paired) return;
    if (controller && now - lastTransmitUs >= 1000000) {
        lastTransmitUs = now;
        const Heartbeat frame{heartbeatProtocol, session, ++sequence, ping, {}};
        esp_now_send(peerMac, reinterpret_cast<const uint8_t*>(&frame), sizeof(frame));
    }
    Heartbeat frame;
    for (unsigned index = 0; index < 8 && xQueueReceive(incoming, &frame, 0) == pdTRUE; ++index) {
        if (controller) {
            if (frame.kind != pong || frame.session != session || frame.sequence != sequence) continue;
        } else {
            if (frame.kind != ping || (frame.session == remoteSession && frame.sequence <= remoteSequence)) continue;
            remoteSession = frame.session;
            remoteSequence = frame.sequence;
            frame.kind = pong;
            if (esp_now_send(peerMac, reinterpret_cast<const uint8_t*>(&frame), sizeof(frame)) != ESP_OK) continue;
        }
        lastPeerMs = static_cast<uint32_t>(now / 1000);
    }
}

bool synchronizeClock() {
    if (!networkConnected()) return false;
    if (!sntpStarted) {
        esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
        if (esp_netif_sntp_init(&config) != ESP_OK) return false;
        sntpStarted = true;
    }
    if (std::time(nullptr) >= 1735689600) return true;
    return esp_netif_sntp_sync_wait(pdMS_TO_TICKS(15000)) == ESP_OK &&
           std::time(nullptr) >= 1735689600;
}

} // namespace grind
