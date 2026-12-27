#include "device.h"
#include "setup_qr.h"

#include <cstdio>
#include <cstring>
#include <driver/i2c.h>
#include <esp_app_desc.h>
#include <esp_log.h>
#include <esp_timer.h>

namespace grind {
namespace {
uint8_t address = 0;
uint8_t screen[1024]{};
uint64_t nextDraw = 0;
uint64_t setupScreenSince = 0;
uint8_t setupQr[setupQrBufferSize]{};
bool setupQrReady = false;

// Original compact 5x7 uppercase glyphs, stored as rows for legibility.
struct Glyph { char character; uint8_t rows[7]; };
constexpr Glyph glyphs[] = {
 {'a',{0,0,14,1,15,17,15}}, {'b',{16,16,30,17,17,17,30}},
 {'c',{0,0,14,17,16,17,14}}, {'d',{1,1,15,17,17,17,15}},
 {'e',{0,0,14,17,31,16,14}}, {'f',{6,8,8,28,8,8,8}},
 {'g',{0,15,17,17,15,1,14}}, {'h',{16,16,30,17,17,17,17}},
 {'i',{4,0,12,4,4,4,14}}, {'j',{2,0,6,2,2,18,12}},
 {'k',{16,16,18,20,24,20,18}}, {'l',{12,4,4,4,4,4,14}},
 {'m',{0,0,26,21,21,21,21}}, {'n',{0,0,30,17,17,17,17}},
 {'o',{0,0,14,17,17,17,14}}, {'p',{0,30,17,17,30,16,16}},
 {'q',{0,15,17,17,15,1,1}}, {'r',{0,0,22,25,16,16,16}},
 {'s',{0,0,15,16,14,1,30}}, {'t',{8,8,28,8,8,9,6}},
 {'u',{0,0,17,17,17,19,13}}, {'v',{0,0,17,17,17,10,4}},
 {'w',{0,0,17,21,21,21,10}}, {'x',{0,0,17,10,4,10,17}},
 {'y',{0,17,17,17,15,1,14}}, {'z',{0,0,31,2,4,8,31}},
 {'A',{14,17,17,31,17,17,17}}, {'B',{30,17,17,30,17,17,30}},
 {'C',{14,17,16,16,16,17,14}}, {'D',{30,17,17,17,17,17,30}},
 {'E',{31,16,16,30,16,16,31}}, {'F',{31,16,16,30,16,16,16}},
 {'G',{14,17,16,23,17,17,15}}, {'H',{17,17,17,31,17,17,17}},
 {'I',{14,4,4,4,4,4,14}}, {'J',{7,2,2,2,18,18,12}},
 {'K',{17,18,20,24,20,18,17}}, {'L',{16,16,16,16,16,16,31}},
 {'M',{17,27,21,21,17,17,17}}, {'N',{17,25,25,21,19,19,17}},
 {'O',{14,17,17,17,17,17,14}}, {'P',{30,17,17,30,16,16,16}},
 {'Q',{14,17,17,17,21,18,13}}, {'R',{30,17,17,30,20,18,17}},
 {'S',{15,16,16,14,1,1,30}}, {'T',{31,4,4,4,4,4,4}},
 {'U',{17,17,17,17,17,17,14}}, {'V',{17,17,17,17,17,10,4}},
 {'W',{17,17,17,21,21,27,17}}, {'X',{17,17,10,4,10,17,17}},
 {'Y',{17,17,10,4,4,4,4}}, {'Z',{31,1,2,4,8,16,31}},
 {'0',{14,17,19,21,25,17,14}}, {'1',{4,12,4,4,4,4,14}},
 {'2',{14,17,1,2,4,8,31}}, {'3',{30,1,1,14,1,1,30}},
 {'4',{2,6,10,18,31,2,2}}, {'5',{31,16,16,30,1,1,30}},
 {'6',{14,16,16,30,17,17,14}}, {'7',{31,1,2,4,8,8,8}},
 {'8',{14,17,17,14,17,17,14}}, {'9',{14,17,17,15,1,1,14}},
 {'.',{0,0,0,0,0,6,6}}, {':',{0,6,6,0,6,6,0}},
 {'-',{0,0,0,31,0,0,0}}, {'/',{1,2,2,4,8,8,16}},
 {'%',{17,2,4,4,8,16,17}}, {'?',{14,17,1,2,4,0,4}}
};

void text(unsigned row, const char* value) {
    size_t length = std::strlen(value);
    const unsigned offset = length > 21 ? (esp_timer_get_time() / 700000) % (length + 4) : 0;
    for (unsigned column = 0; column < 21; ++column) {
        unsigned index = column + offset;
        char character = index < length ? value[index] : ' ';
        for (const auto& glyph : glyphs) {
            if (glyph.character != character) continue;
            for (unsigned y = 0; y < 7; ++y) {
                for (unsigned x = 0; x < 5; ++x) {
                    if (glyph.rows[y] & (1 << (4 - x))) screen[row * 128 + column * 6 + x] |= 1 << y;
                }
            }
            break;
        }
    }
}

esp_err_t write(const uint8_t* bytes, size_t count) {
    return i2c_master_write_to_device(I2C_NUM_0, address, bytes, count, pdMS_TO_TICKS(40));
}

void flush() {
    for (unsigned row = 0; row < 8; ++row) {
        uint8_t command[] = {0, static_cast<uint8_t>(0xb0 | row), 2, 0x10};
        if (write(command, sizeof(command)) != ESP_OK) return;
        uint8_t data[129];
        data[0] = 0x40;
        std::memcpy(data + 1, screen + row * 128, 128);
        if (write(data, sizeof(data)) != ESP_OK) return;
    }
}

void drawSetupQr() {
    text(0, "Join Wi-Fi");
    text(1, "first then");
    text(2, "scan login");
    text(5, "Next page:");
    text(6, "setup IP");
    text(7, "and login");
    for (int y = 0; y < 64; ++y) {
        for (int x = 64; x < 128; ++x) {
            if (setupQrPixel(setupQr, x - 64, y)) screen[(y / 8) * 128 + x] |= 1 << (y % 8);
        }
    }
}

void passwordLines(unsigned firstRow, const char* value) {
    // Wrap at word separators, retaining the hyphen for exact transcription.
    char line[22]{};
    size_t used = 0;
    unsigned row = firstRow;
    for (const char* start = value; *start && row < 8;) {
        const char* end = std::strchr(start, '-');
        size_t length = end ? static_cast<size_t>(end - start + 1) : std::strlen(start);
        if (used && used + length > 21) { line[used] = 0; text(row++, line); used = 0; }
        if (length > 21 || row >= 8) break;
        std::memcpy(line + used, start, length); used += length;
        start += length;
    }
    if (used && row < 8) { line[used] = 0; text(row, line); }
}
} // namespace

void startDisplay() {
    if (!controller) return;
    i2c_config_t config{};
    config.mode = I2C_MODE_MASTER;
    config.sda_io_num = GPIO_NUM_8;
    config.scl_io_num = GPIO_NUM_9;
    config.sda_pullup_en = GPIO_PULLUP_ENABLE;
    config.scl_pullup_en = GPIO_PULLUP_ENABLE;
    config.master.clk_speed = 100000;
    if (i2c_param_config(I2C_NUM_0, &config) != ESP_OK || i2c_driver_install(I2C_NUM_0, config.mode, 0, 0, 0) != ESP_OK) return;
    const uint8_t initialize[] = {0,0xae,0xd5,0x80,0xa8,0x3f,0xd3,0,0x40,0xad,0x8b,0xa1,0xc8,0xda,0x12,0x81,0x7f,0xd9,0x22,0xdb,0x35,0xa4,0xa6,0xaf};
    for (uint8_t candidate : {0x3c, 0x3d}) {
        address = candidate;
        if (write(initialize, sizeof(initialize)) == ESP_OK) { ESP_LOGI("oled", "SH1106 status screen ready at 0x%02x", address); return; }
    }
    address = 0;
    ESP_LOGW("oled", "Display not detected on SDA8/SCL9");
}

void serviceDisplay() {
    uint64_t now = esp_timer_get_time();
    if (!controller || !address || now < nextDraw) return;
    nextDraw = now + 700000;
    std::memset(screen, 0, sizeof(screen));
    char ssid[33], ip[16], line[96];
    networkIdentity(ssid, sizeof(ssid), ip, sizeof(ip));
    PeerStatus peer;
    bool linked = peerSnapshot(peer);
    const bool setup = setupHotspot();
    if (setup && !setupScreenSince) {
        setupScreenSince = now;
        setupQrReady = encodeSetupQr(setupPassword(), setupQr);
    } else if (!setup && setupScreenSince) {
        setupScreenSince = 0;
        setupQrReady = false;
        eraseSecret(setupQr, sizeof(setupQr));
    }
    // Alternate status and browser access details; this screen is independent
    // of the later encoder menu and remains usable without connected scales.
    // Keep the QR still for 20 seconds to allow camera focus, followed by ten
    // seconds each of hotspot details and sign-in details.
    const uint64_t setupPhase = setup ? (now - setupScreenSince) % 40000000 : 0;
    const bool pinned = updateScreenActive();
    const bool qrPage = !pinned && setup && setupQrReady && setupPhase < 20000000;
    const unsigned page = pinned ? 1 : setup ? 2 : (now / 6000000) % 3;
    if (qrPage) { drawSetupQr(); flush(); return; }
    if (page == 0) {
        text(0, "GC-S3");
        text(1, ssid[0] ? ssid : "Wi-Fi disconnected");
        std::snprintf(line, sizeof(line), "IP %s", ip[0] ? ip : "unavailable"); text(2, line);
        text(4, "GC-C3");
        text(5, linked && peer.wifi ? peer.ssid : "Wi-Fi disconnected");
        std::snprintf(line, sizeof(line), "IP %s", linked && peer.wifi ? peer.ip : "unavailable"); text(6, line);
    } else if (page == 1) {
        text(0, pinned ? "Updating firmware" : "Firmware updates");
        std::snprintf(line, sizeof(line), "GC-S3  %s", esp_app_get_description()->version); text(2, line);
        std::snprintf(line, sizeof(line), "GC-C3  %s", linked ? peer.version : "Disconnected"); text(3, line);
        text(5, otaState());
        if (pinned) {
            char target[32]; updateTarget(target, sizeof(target));
            if (!linked) std::snprintf(line, sizeof(line), "GC-C3 reconnecting");
            else if (std::strcmp(peer.version, target)) std::snprintf(line, sizeof(line), "%s", peer.busy ? "GC-C3 updating" : "Waiting for GC-C3");
            else std::snprintf(line, sizeof(line), "GC-S3 %u%%", updateProgress.load());
        } else std::snprintf(line, sizeof(line), "%u%%  Allow OTA: %s", updateProgress.load(), allowUpdate ? "Yes" : "No");
        text(7, line);
    } else {
        if (setup && setupPhase < 30000000) {
            text(0, "Join setup Wi-Fi");
            text(2, "GrindControllerS3");
            std::snprintf(line, sizeof(line), "Pass: %s", hotspotPassword()); text(4, line);
            text(6, "Then scan QR to"); text(7, "open setup page");
        } else {
            text(0, setup ? "Setup sign-in" : "Device sign-in");
            std::snprintf(line, sizeof(line), "https://%s", setup ? "192.168.4.1" : ip); text(2, line);
            text(4, "User: owner");
            text(5, "Pass:");
            passwordLines(6, setup ? setupPassword() : ownerPassword());
        }
    }
    flush();
}
} // namespace grind
