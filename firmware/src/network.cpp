#include "device.h"
#include "ui.h"

#include <cstdio>
#include <cstring>
#include <ctime>
#include <esp_app_desc.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_netif_sntp.h>
#include <esp_now.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <freertos/queue.h>
#include <mbedtls/md.h>
extern "C" {
#include <mbedtls/constant_time.h>
}

namespace grind {
namespace {
constexpr char tag[] = "network";
constexpr uint32_t magic = 0x47434f02;
enum Kind : uint8_t { statusMessage = 1, wifiMessage = 2, permissionMessage = 3, resetMessage = 4, resetAck = 5 };
struct Frame {
    uint32_t magic, boot, sequence, recipient;
    uint16_t protocol;
    uint8_t kind, reserved;
    union {
        PeerStatus status;
        WifiRequest wifi;
    };
    uint8_t authentication[16]{};
    Frame() : magic{}, boot{}, sequence{}, recipient{}, protocol{}, kind{}, reserved{}, status{} {}
};
static_assert(sizeof(Frame) <= 250, "ESP-NOW frame exceeds v1 MTU");
std::atomic<bool> connected{false}, reconnect{false}, candidateBusy{false}, hotspot{false};
std::atomic<bool> hotspotRequested{false};
std::atomic<bool> resetRequested{false};
std::atomic<unsigned> reason{0};
std::atomic<uint32_t> lastPeerMs{0};
std::atomic<const char*> setupState{"Idle"};
esp_netif_t* station = nullptr;
QueueHandle_t incoming = nullptr, wifiRequests = nullptr;
SemaphoreHandle_t peerMutex = nullptr;
PeerStatus remote;
Settings savedNetwork;
AccessPoint savedAccessPoint;
std::atomic<bool> configured{false}, switching{false};
bool paired = false;
std::atomic<bool> sntpStarted{false};
uint8_t peerMac[6]{};
uint8_t messageKey[16]{};
uint32_t boot = 0, sequence = 0, remoteBoot = 0, remoteSequence = 0;
uint64_t lastTransmit = 0, nextConnection = 0, lastHop = 0, offlineSince = 0;
uint64_t candidateDeadline = 0, lastConfigTransmit = 0, hotspotUntil = 0;
uint64_t resetDeadline = 0, lastResetTransmit = 0;
uint32_t resetId = 0;
bool resetAcknowledged = false;
WifiRequest candidate;
bool candidateConnected = false;
unsigned authTimeouts = 0;
int8_t defaultTxPower = 78;

void onEvent(void*, esp_event_base_t base, int32_t id, void* data) {
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) reconnect = configured.load();
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        connected = false;
        const auto* event = static_cast<const wifi_event_sta_disconnected_t*>(data);
        reason = event->reason;
        ESP_LOGW(tag, "Wi-Fi disconnected reason=%u RSSI=%d", event->reason, event->rssi);
        if (!switching) reconnect = configured || candidateBusy.load();
    }
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        connected = true;
        if(sntpStarted && esp_netif_sntp_start()!=ESP_OK)ESP_LOGW(tag,"Clock synchronization could not start");
        ESP_LOGI(tag, "Wi-Fi connected");
    }
}

esp_err_t connectTo(const char* ssid, const char* password, const AccessPoint& ap) {
    wifi_config_t connection{};
    std::memcpy(connection.sta.ssid, ssid, std::strlen(ssid));
    std::memcpy(connection.sta.password, password, std::strlen(password));
    connection.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    connection.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    connection.sta.threshold.rssi = -90;
    connection.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    connection.sta.pmf_cfg.capable = true;
    if (ap.channel) {
        connection.sta.bssid_set = true;
        std::memcpy(connection.sta.bssid, ap.address, 6);
        connection.sta.channel = ap.channel;
    }
    switching = true;
    esp_wifi_disconnect();
    connected = false;
    const esp_err_t error = esp_wifi_set_config(WIFI_IF_STA, &connection);
    switching = false;
    reconnect = true;
    nextConnection = esp_timer_get_time() + 300000;
    std::memset(connection.sta.password, 0, sizeof(connection.sta.password));
    return error;
}

void receive(const esp_now_recv_info_t* info, const uint8_t* data, int length) {
    if (!info || !incoming || length != sizeof(Frame) || std::memcmp(info->src_addr, peerMac, 6) != 0) return;
    Frame frame;
    std::memcpy(&frame, data, sizeof(frame));
    unsigned char digest[32];
    if (frame.magic != magic || frame.protocol != linkProtocol || frame.reserved || !frame.sequence) return;
    if (mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), messageKey, sizeof(messageKey),
                        data, offsetof(Frame, authentication), digest) == 0 &&
        mbedtls_ct_memcmp(digest, frame.authentication, sizeof(frame.authentication)) == 0) xQueueSend(incoming, &frame, 0);
}

void send(Frame& frame) {
    frame.magic = magic;
    frame.protocol = linkProtocol;
    frame.boot = boot;
    frame.sequence = ++sequence;
    unsigned char digest[32];
    if (mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), messageKey, sizeof(messageKey),
                        reinterpret_cast<uint8_t*>(&frame), offsetof(Frame, authentication), digest) != 0) return;
    std::memcpy(frame.authentication, digest, sizeof(frame.authentication));
    esp_now_send(peerMac, reinterpret_cast<uint8_t*>(&frame), sizeof(frame));
}

void makeStatus(PeerStatus& value) {
    std::snprintf(value.version, sizeof(value.version), "%s", esp_app_get_description()->version);
    updateTarget(value.target, sizeof(value.target));
    networkIdentity(value.ssid, sizeof(value.ssid), value.ip, sizeof(value.ip));
    currentAccessPoint(value.accessPoint);
    value.boot = boot;
    value.healthy = healthyBoot;
    value.wifi = connected;
    value.allowed = allowUpdate;
    value.busy = updating || candidateBusy || !uiAllowsUpdate();
}

void finishCandidate(bool success) {
    if (success) {
        setupState = "Connected on both boards";
        savedNetwork = settingsSnapshot();
        savedAccessPoint = candidate.accessPoint;
        configured = true;
        hotspotUntil = esp_timer_get_time() + 15000000;
    } else {
        setupState = "Connection failed; previous settings restored";
        connectTo(savedNetwork.ssid, savedNetwork.password, savedAccessPoint);
        configured = savedNetwork.ssid[0];
        if (!configured) reconnect = false;
    }
    candidateBusy = false;
    candidateConnected = false;
    eraseSecret(&candidate, sizeof(candidate));
}

bool clearNetwork() {
    WifiRequest empty{};
    if (!commitWifi(empty)) return false;
    eraseSecret(savedNetwork.ssid, sizeof(savedNetwork.ssid));
    eraseSecret(savedNetwork.password, sizeof(savedNetwork.password));
    savedAccessPoint = AccessPoint{};
    configured = false;
    switching = true;
    esp_wifi_disconnect();
    switching = false;
    connected = false;
    reconnect = false;
    offlineSince = esp_timer_get_time();
    setupState = "Wi-Fi cleared; join the protected setup hotspot";
    return true;
}
} // namespace

esp_err_t startNetwork(const Settings& settings, const AccessPoint& preferred) {
    savedNetwork = settings;
    savedAccessPoint = preferred;
    configured = settings.ssid[0];
    boot = esp_random();
    peerMutex = xSemaphoreCreateMutex();
    incoming = xQueueCreate(5, sizeof(Frame));
    wifiRequests = xQueueCreate(1, sizeof(WifiRequest));
    if (!peerMutex || !incoming || !wifiRequests) return ESP_ERR_NO_MEM;
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    station = esp_netif_create_default_wifi_sta();
    if (!station) return ESP_ERR_NO_MEM;
    // Browser-session expiry needs a clock even when firmware updates are No.
    // Start asynchronously only after an IP is obtained; never block menu input.
    esp_sntp_config_t clock = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    clock.start=false;
    sntpStarted=esp_netif_sntp_init(&clock)==ESP_OK;
    ESP_ERROR_CHECK(esp_netif_set_hostname(station, deviceName));
    if (controller && !esp_netif_create_default_wifi_ap()) return ESP_ERR_NO_MEM;
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, onEvent, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, onEvent, nullptr));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    if (configured) connectTo(settings.ssid, settings.password, preferred);
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    esp_wifi_get_max_tx_power(&defaultTxPower);
    if (settings.paired) {
        std::memcpy(peerMac, settings.peer, 6);
        std::memcpy(messageKey, settings.lmk, sizeof(messageKey));
        ESP_ERROR_CHECK(esp_now_init());
        ESP_ERROR_CHECK(esp_now_set_pmk(settings.pmk));
        esp_now_peer_info_t peer{};
        std::memcpy(peer.peer_addr, settings.peer, 6);
        std::memcpy(peer.lmk, settings.lmk, 16);
        peer.ifidx = WIFI_IF_STA;
        peer.encrypt = true;
        ESP_ERROR_CHECK(esp_now_add_peer(&peer));
        ESP_ERROR_CHECK(esp_now_register_recv_cb(receive));
        paired = true;
    }
    offlineSince = esp_timer_get_time();
    return ESP_OK;
}

bool networkConnected() { return connected; }
bool currentAccessPoint(AccessPoint& ap) {
    wifi_ap_record_t record{};
    if (!connected || esp_wifi_sta_get_ap_info(&record) != ESP_OK) return false;
    std::memcpy(ap.address, record.bssid, 6);
    ap.channel = record.primary;
    return true;
}

void networkIdentity(char* ssid, size_t ssidCapacity, char* ip, size_t ipCapacity) {
    ssid[0] = ip[0] = 0;
    wifi_ap_record_t record{};
    esp_netif_ip_info_t info{};
    if (connected && esp_wifi_sta_get_ap_info(&record) == ESP_OK && esp_netif_get_ip_info(station, &info) == ESP_OK) {
        std::snprintf(ssid, ssidCapacity, "%.*s", 32, reinterpret_cast<char*>(record.ssid));
        std::snprintf(ip, ipCapacity, IPSTR, IP2STR(&info.ip));
    }
}

bool peerConnected() {
    uint32_t last = lastPeerMs;
    return last && static_cast<uint32_t>(esp_timer_get_time() / 1000) - last < 5000;
}
bool peerSnapshot(PeerStatus& status) {
    if (!peerMutex) return false;
    xSemaphoreTake(peerMutex, portMAX_DELAY);
    status = remote;
    xSemaphoreGive(peerMutex);
    return peerConnected();
}

void servicePeer() {
    const uint64_t now = esp_timer_get_time();
    if (!connected && reconnect.load() && now >= nextConnection) {
        reconnect = false;
        nextConnection = now + 3000000;
        if (!controller && reason == WIFI_REASON_AUTH_EXPIRE && ++authTimeouts % 3 == 0) esp_wifi_set_max_tx_power((authTimeouts / 3) % 2 ? 44 : defaultTxPower);
        if (esp_wifi_connect() != ESP_OK) reconnect = true;
    }
    if (connected) { authTimeouts = 0; offlineSince = now; }
    if (!controller && !configured && !candidateBusy && !connected && now - lastHop > 500000) {
        lastHop = now;
        esp_wifi_set_channel(1 + ((now / 500000) % 13), WIFI_SECOND_CHAN_NONE);
    }
    if (!paired) return;
    if (now - lastTransmit > 700000) {
        lastTransmit = now;
        Frame frame;
        frame.kind = statusMessage;
        frame.recipient = remoteBoot;
        makeStatus(frame.status);
        send(frame);
    }
    Frame frame;
    for (unsigned index = 0; index < 5 && xQueueReceive(incoming, &frame, 0) == pdTRUE; ++index) {
        if (frame.boot == remoteBoot && frame.sequence <= remoteSequence) continue;
        if (frame.kind == statusMessage) {
            if (frame.recipient && frame.recipient != boot) continue;
            if (!std::memchr(frame.status.version, 0, sizeof(frame.status.version)) ||
                !std::memchr(frame.status.target, 0, sizeof(frame.status.target)) ||
                !std::memchr(frame.status.ssid, 0, sizeof(frame.status.ssid)) ||
                !std::memchr(frame.status.ip, 0, sizeof(frame.status.ip))) continue;
            remoteBoot = frame.boot;
            remoteSequence = frame.sequence;
            xSemaphoreTake(peerMutex, portMAX_DELAY);
            remote = frame.status;
            xSemaphoreGive(peerMutex);
            if (frame.recipient == boot) lastPeerMs = now / 1000;
        } else if (frame.recipient == boot && frame.boot == remoteBoot && peerConnected()) {
            remoteSequence = frame.sequence;
            if (controller && frame.kind == resetAck && resetId && frame.wifi.id == resetId) {
                resetAcknowledged = true;
            } else if (!controller && frame.kind == resetMessage && !candidateBusy && !updating) {
                if (clearNetwork()) {
                    Frame ack;
                    ack.kind = resetAck;
                    ack.recipient = remoteBoot;
                    ack.wifi.id = frame.wifi.id;
                    send(ack);
                }
            } else if (!controller && frame.kind == wifiMessage && std::memchr(frame.wifi.ssid, 0, 33) && std::memchr(frame.wifi.password, 0, 64)) {
                if (!candidateBusy && std::strcmp(frame.wifi.ssid, savedNetwork.ssid) == 0 &&
                    std::strcmp(frame.wifi.password, savedNetwork.password) == 0 && connected &&
                    std::memcmp(&frame.wifi.accessPoint, &savedAccessPoint, sizeof(AccessPoint)) == 0) continue;
                queueWifi(frame.wifi);
            } else if (!controller && frame.kind == permissionMessage && !candidateBusy) {
                if (allowUpdate.load() != frame.status.allowed) setUpdatePermission(frame.status.allowed);
            }
        }
    }
    if (controller && peerConnected()) {
        PeerStatus status;
        peerSnapshot(status);
        if (status.allowed != allowUpdate.load()) {
            Frame permission;
            permission.kind = permissionMessage;
            permission.recipient = status.boot;
            permission.status.allowed = allowUpdate;
            send(permission);
        }
    }
}

bool queueWifi(const WifiRequest& request) {
    if (!wifiRequests || updating || candidateBusy.exchange(true)) return false;
    if (xQueueSend(wifiRequests, &request, 0) != pdTRUE) { candidateBusy = false; return false; }
    setupState = "Testing Wi-Fi";
    return true;
}
bool wifiSetupBusy() { return candidateBusy; }
const char* wifiSetupState() { return setupState.load(); }

bool queueNetworkReset() {
    if (!controller || updating || !peerConnected() || candidateBusy.exchange(true)) return false;
    resetRequested = true;
    setupState = "Resetting paired Wi-Fi";
    return true;
}

void serviceWifiSetup() {
    const uint64_t now = esp_timer_get_time();
    if (resetRequested.exchange(false)) {
        resetId = esp_random() | 1;
        resetDeadline = now + 15000000;
        resetAcknowledged = false;
    }
    if (resetId) {
        PeerStatus status;
        bool linked = peerSnapshot(status);
        if (resetAcknowledged) {
            const bool cleared = clearNetwork();
            if (!cleared) setupState = "Could not save S3 Wi-Fi reset";
            resetId = 0;
            candidateBusy = false;
        } else if (now >= resetDeadline) {
            setupState = "C3 reset unconfirmed; S3 Wi-Fi retained";
            resetId = 0;
            candidateBusy = false;
        } else if (linked && now - lastResetTransmit >= 500000) {
            lastResetTransmit = now;
            Frame frame;
            frame.kind = resetMessage;
            frame.recipient = status.boot;
            frame.wifi.id = resetId;
            send(frame);
        }
        return;
    }
    WifiRequest queued;
    if (xQueueReceive(wifiRequests, &queued, 0) == pdTRUE) {
        candidate = queued;
        eraseSecret(&queued, sizeof(queued));
        candidateDeadline = now + 120000000;
        candidateConnected = false;
        if (connectTo(candidate.ssid, candidate.password, candidate.accessPoint) != ESP_OK) finishCandidate(false);
    }
    if (!candidateBusy) return;
    if (connected && !candidateConnected) {
        currentAccessPoint(candidate.accessPoint);
        candidateConnected = true;
        setupState = controller ? "Synchronizing C3 Wi-Fi" : "Wi-Fi verified";
    }
    if (candidateConnected && connected) {
        if (!controller || !paired) { finishCandidate(commitWifi(candidate)); return; }
        PeerStatus status;
        if (peerSnapshot(status)) {
            if (status.wifi && std::strcmp(status.ssid, candidate.ssid) == 0 &&
                std::memcmp(&status.accessPoint, &candidate.accessPoint, sizeof(AccessPoint)) == 0 && !status.busy) {
                finishCandidate(commitWifi(candidate));
                return;
            }
            if (now - lastConfigTransmit > 1000000) {
                lastConfigTransmit = now;
                Frame frame;
                frame.kind = wifiMessage;
                frame.recipient = status.boot;
                frame.wifi = candidate;
                send(frame);
            }
        }
    }
    if (now > candidateDeadline) finishCandidate(false);
}

bool setupHotspot() { return hotspot; }
void openSetupHotspot() { hotspotRequested = true; }
void serviceSetupHotspot(const char* password) {
    if (!controller) return;
    uint64_t now = esp_timer_get_time();
    if (hotspotRequested.exchange(false)) hotspotUntil = now + 600000000;
    const bool recovery = !configured || (!connected && now - offlineSince > 90000000);
    const bool wanted = recovery || now < hotspotUntil;
    if (wanted == hotspot.load()) return;
    if (wanted) {
        wifi_config_t ap{};
        std::strcpy(reinterpret_cast<char*>(ap.ap.ssid), deviceName);
        std::strncpy(reinterpret_cast<char*>(ap.ap.password), password, sizeof(ap.ap.password) - 1);
        ap.ap.ssid_len = std::strlen(deviceName);
        ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
        ap.ap.channel = savedAccessPoint.channel ? savedAccessPoint.channel : 6;
        ap.ap.max_connection = 2;
        if (esp_wifi_set_mode(WIFI_MODE_APSTA) == ESP_OK && esp_wifi_set_config(WIFI_IF_AP, &ap) == ESP_OK) {
            hotspot = true;
            ESP_LOGI(tag, "Protected setup hotspot open");
        }
    } else if (esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK) { hotspot = false; ESP_LOGI(tag, "Setup hotspot closed"); }
}

bool synchronizeClock() {
    if (!connected) return false;
    if (!sntpStarted) {
        esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
        if (esp_netif_sntp_init(&config) != ESP_OK) return false;
        sntpStarted = true;
    }
    if (std::time(nullptr) >= 1735689600) return true;
    return esp_netif_sntp_sync_wait(pdMS_TO_TICKS(15000)) == ESP_OK && std::time(nullptr) >= 1735689600;
}
} // namespace grind
