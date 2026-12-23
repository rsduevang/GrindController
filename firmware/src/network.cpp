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
std::atomic<uint32_t> lastPeerMs{0};
bool configured = false, paired = false, sntpStarted = false;
uint8_t peerMac[6]{};
QueueHandle_t incoming = nullptr;
uint32_t session = 0, sequence = 0, remoteSession = 0, remoteSequence = 0;
uint64_t lastTransmitUs = 0;

void onEvent(void*, esp_event_base_t base, int32_t id, void*) {
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START && configured) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        connected = false;
        lastPeerMs = 0;
        if (configured) esp_wifi_connect();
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

esp_err_t startNetwork(const Settings& settings) {
    configured = settings.ssid[0] != '\0';
    esp_err_t error = esp_netif_init();
    if (error != ESP_OK) return error;
    if ((error = esp_event_loop_create_default()) != ESP_OK) return error;
    if (!esp_netif_create_default_wifi_sta()) return ESP_ERR_NO_MEM;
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
        connection.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
        connection.sta.pmf_cfg.capable = true;
        if ((error = esp_wifi_set_config(WIFI_IF_STA, &connection)) != ESP_OK) return error;
    }
    if ((error = esp_wifi_start()) != ESP_OK) return error;
    if ((error = esp_wifi_set_ps(WIFI_PS_NONE)) != ESP_OK) return error;
    return initializePeer(settings);
}

bool networkConnected() { return connected.load(); }

bool peerConnected() {
    const uint32_t last = lastPeerMs.load();
    return last != 0 && static_cast<uint32_t>(esp_timer_get_time() / 1000) - last < 3500;
}

void servicePeer() {
    if (!paired || !networkConnected()) return;
    const uint64_t now = esp_timer_get_time();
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
