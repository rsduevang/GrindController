#include <Arduino.h>
#include <WiFi.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_heap_caps.h>
#include <esp_flash.h>
#include "checks.h"

#if CONFIG_IDF_TARGET_ESP32S3
constexpr bool controller = true;
constexpr int bootPin = 0;
constexpr char role[] = "S3 coffee";
#elif CONFIG_IDF_TARGET_ESP32C3
constexpr bool controller = false;
constexpr int bootPin = 9;
constexpr char role[] = "C3 water";
#else
#error Wrong target
#endif
static_assert(PIXEL_PIN != 14, "Reserved for future motor interface");
constexpr uint32_t MiB = 1024 * 1024;
constexpr uint8_t broadcastMac[] = {255,255,255,255,255,255};
QueueHandle_t inbox;
bool fault, radioReady, bootPassed, pixelConfirmed, pressed;
uint32_t sessionId, sequence, replies, lastRx, lastTx, lastReport, lastButton, started;
uint32_t flashBytes, psramBytes;
int networks = -1, devices = -1;
bool ramOK, psramOK;

void pixel(uint8_t r, uint8_t g, uint8_t b) {
    neopixelWrite(PIXEL_PIN, r, g, b);
}

void colors() {
    pixel(20,0,0); delay(650);
    pixel(0,20,0); delay(650);
    pixel(0,0,20); delay(650);
}

bool testBlock(size_t bytes, uint32_t caps) {
    auto p = static_cast<uint32_t *>(heap_caps_malloc(bytes, caps | MALLOC_CAP_8BIT));
    bool ok = diag::memoryTest(p, bytes / sizeof(uint32_t));
    free(p);
    return ok;
}

// Only enqueue diagnostic frames. No actuator, persistent settings or remote commands.
void receive(const uint8_t *, const uint8_t *data, int len) {
    if (len != sizeof(diag::Frame)) return;
    diag::Frame f;
    memcpy(&f, data, sizeof(f));
    if (f.signature == diag::magic) xQueueSend(inbox, &f, 0);
}

bool startRadio() {
    inbox = xQueueCreate(8, sizeof(diag::Frame));
    if (!inbox || esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE) != ESP_OK ||
        esp_now_init() != ESP_OK) return false;
    esp_now_peer_info_t peer{};
    memcpy(peer.peer_addr, broadcastMac, 6);
    peer.channel = 1;
    peer.ifidx = WIFI_IF_STA;
    return esp_now_add_peer(&peer) == ESP_OK && esp_now_register_recv_cb(receive) == ESP_OK;
}

void sendFrame(const diag::Frame &f) {
    if (esp_now_send(broadcastMac, reinterpret_cast<const uint8_t *>(&f), sizeof(f)) != ESP_OK)
        Serial.println("WARN: ESP-NOW transmit queue rejected frame");
}

void serviceRadio(uint32_t now) {
    if (!radioReady) return;
    if (controller && now - lastTx >= 1000) {
        lastTx = now;
        sendFrame({diag::magic, sessionId, ++sequence, diag::ping, {}});
    }
    diag::Frame f;
    for (int i=0; i<8 && xQueueReceive(inbox, &f, 0)==pdTRUE; ++i) {
        if (!diag::accepts(f, controller, sessionId, sequence)) continue;
        if (controller && replies && lastRx - lastTx < 1000) continue;
        if (!controller) {
            if (replies && now-lastRx < 250) continue;
            f.kind = diag::pong;
            sendFrame(f);
        }
        ++replies;
        lastRx = now;
    }
}

bool linked(uint32_t now) { return replies && now - lastRx < 3500; }
bool complete(uint32_t now) {
    return !fault && bootPassed && pixelConfirmed && networks > 0 && devices > 0 &&
           linked(now) && now-started >= 60000;
}

void report(uint32_t now) {
    Serial.printf("\nGrindController diagnostics 0.0.1 | %s | %s rev %u | reset %d\n",
                  role, ESP.getChipModel(), ESP.getChipRevision(), int(esp_reset_reason()));
    Serial.printf("Flash %u MiB | RAM sample %s | PSRAM %u MiB %s\n",
                  flashBytes/MiB, ramOK?"PASS":"FAIL", psramBytes/MiB,
                  !controller?"N/A":psramOK?"PASS":"FAIL");
    Serial.printf("Wi-Fi APs %d | BLE advertisers %d | BOOT %s | RGB %s\n",
                  networks, devices, bootPassed?"PASS":"pending", pixelConfirmed?"confirmed":"pending");
    Serial.printf("ESP-NOW %s | %s %u | uptime %us | internal heap free %u min %u\n",
                  !radioReady?"FAIL":linked(now)?"online":replies?"lost":"waiting",
                  controller?"round trips":"requests", replies, now/1000,
                  ESP.getFreeHeap(), ESP.getMinFreeHeap());
    Serial.printf("%s | stability %us/60 | press and release BOOT, r=RGB cycle, y=confirm RGB, s=status\n",
                  fault?"FAIL":complete(now)?"PASS":"CHECK", ((now-started) >= 60000 ? 60u : (now-started)/1000u));
}

void setup() {
    Serial.begin(115200);
    pinMode(bootPin, INPUT_PULLUP);
    delay(1500);
    Serial.println("USB diagnostics only. RGB self-test then BLE and Wi-Fi scans.");
    colors();
    flashBytes = ESP.getFlashChipSize();
    ramOK = testBlock(16*1024, MALLOC_CAP_INTERNAL);
    if (controller) {
        psramBytes = ESP.getPsramSize();
        psramOK = psramBytes >= 7*MiB && testBlock(256*1024, MALLOC_CAP_SPIRAM);
    }
    fault = !ramOK || flashBytes < (controller?16u:4u)*MiB || (controller && !psramOK);
    BLEDevice::init("");
    if (BLEDevice::getInitialized()) {
        BLEScan *scan = BLEDevice::getScan();
        scan->setActiveScan(false);
        devices = scan->start(5, false).getCount();
        scan->clearResults();
        BLEDevice::deinit(true);
    }
    if (WiFi.mode(WIFI_STA)) {
        WiFi.disconnect();
        networks = WiFi.scanNetworks(false, true, true, 250);
        WiFi.scanDelete();
        sessionId = esp_random();
        radioReady = startRadio();
    }
    fault |= !radioReady || devices < 0 || networks < 0;
    started = lastReport = millis();
    report(started);
}

void loop() {
    if (Serial.available()) {
        int c = Serial.read();
        if (c=='r') { pixelConfirmed=false; colors(); }
        if (c=='y') pixelConfirmed=true;
        if (c=='s' || c=='y') report(millis());
    }
    uint32_t now=millis();
    if (now-lastButton >= 40) {
        lastButton=now;
        if (!digitalRead(bootPin)) pressed=true;
        else if (pressed && !bootPassed) {
            bootPassed=true;
            Serial.println("BOOT press and release PASS");
        }
    }
    serviceRadio(now);
    if (now-lastReport >= 5000) {
        lastReport=now;
        fault |= !heap_caps_check_integrity_all(true) || !testBlock(4096, MALLOC_CAP_INTERNAL);
        report(now);
    }
    static uint32_t lastPixel;
    if (now-lastPixel >= 150) {
        lastPixel=now;
        if (fault) pixel(20,0,0);
        else if (!linked(now) && !replies) pixel(12,0,15);
        else if (complete(now)) pixel(0,20,0);
        else pixel(20,10,0);
    }
    delay(10);
}
