#include "device.h"
#include "setup_qr.h"
#include "vendor/font_data.h"
#include <nvs.h>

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

std::atomic<unsigned> selectedFont{0};
std::atomic<bool> previewFonts{false};
std::atomic<uint32_t> previewSince{0};
const fonts::Font* drawingFont = &fonts::all[0];

unsigned activeFont() {
    if (!previewFonts || updateScreenActive()) return selectedFont;
    const uint32_t elapsed = static_cast<uint32_t>(esp_timer_get_time() / 1000) - previewSince.load();
    return (selectedFont.load() + elapsed / 10000) % 3;
}
unsigned nextCharacter(const char*& value) {
    unsigned code = static_cast<unsigned char>(*value++);
    if ((code & 0xe0) == 0xc0 && (static_cast<unsigned char>(*value) & 0xc0) == 0x80) {
        code = ((code & 31) << 6) | (static_cast<unsigned char>(*value++) & 63);
    }
    return code < 256 ? code : '?';
}
const fonts::Glyph& glyph(unsigned code) {
    const auto& value = drawingFont->glyphs[code];
    return value.advance ? value : drawingFont->glyphs['?'];
}
unsigned textWidth(const char* value) {
    unsigned width = 0;
    while (*value) width += glyph(nextCharacter(value)).advance;
    return width;
}
void text(unsigned row, const char* value, unsigned clipWidth = 128) {
    if (row >= 5) return;
    const unsigned width = textWidth(value);
    int cursor = width > clipWidth ? -static_cast<int>((esp_timer_get_time() / 140000) % (width + 24)) : 0;
    const int baseline = row * 12 + drawingFont->ascent;
    while (*value) {
        const auto& letter = glyph(nextCharacter(value));
        for (unsigned y = 0; y < letter.height; ++y) {
            const int py = baseline - static_cast<int>(letter.height) - letter.y + static_cast<int>(y);
            if (py < 0 || py >= 64) continue;
            for (unsigned x = 0; x < letter.width; ++x) {
                const int px = cursor + letter.x + x;
                if (px >= 0 && px < static_cast<int>(clipWidth) && px < 128 &&
                    (letter.rows[y] & (1u << (letter.width - 1 - x)))) screen[(py / 8) * 128 + px] |= 1 << (py % 8);
            }
        }
        cursor += letter.advance;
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
    text(0, "Join Wi-Fi", 64);
    text(1, "then scan", 64);
    text(2, "to sign in", 64);
    text(4, "Setup", 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 64; x < 128; ++x)
            if (setupQrPixel(setupQr, x - 64, y)) screen[(y / 8) * 128 + x] |= 1 << (y % 8);
}

void passwordLines(const char* value) {
    // Word-aware wrapping is measured in pixels for proportional fonts too.
    char line[96] = "Pass: ";
    size_t used = std::strlen(line);
    unsigned row = 2;
    for (const char* start = value; *start && row < 5;) {
        const char* end = std::strchr(start, '-');
        size_t length = end ? static_cast<size_t>(end - start + 1) : std::strlen(start);
        char candidate[96];
        std::memcpy(candidate, line, used);
        std::memcpy(candidate + used, start, length);
        candidate[used + length] = 0;
        if (used && textWidth(candidate) > 128) { line[used] = 0; text(row++, line); used = 0; }
        if (row >= 5) break;
        std::memcpy(line + used, start, length); used += length;
        start += length;
    }
    if (used && row < 5) { line[used] = 0; text(row, line); }
}
} // namespace

void startDisplay() {
    if (!controller) return;
    nvs_handle_t store;
    if (nvs_open("grind_ui", NVS_READONLY, &store) == ESP_OK) {
        uint8_t font = 0;
        if (nvs_get_u8(store, "font", &font) == ESP_OK && font < 3) selectedFont = font;
        nvs_close(store);
    }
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
    drawingFont = &fonts::all[activeFont()];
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
    if (!pinned && previewFonts) {
        std::snprintf(line, sizeof(line), "%u/3 %s", activeFont() + 1, drawingFont->name); text(0, line);
        text(1, "GC-S3 192.168.0.148");
        text(2, "GC-C3 0.0.7");
        text(3, "User: owner");
        text(4, "Pass: coffee42"); // Synthetic comparison text, never an actual credential.
        flush(); return;
    }
    if (qrPage) { drawSetupQr(); flush(); return; }
    if (page == 0) {
        std::snprintf(line, sizeof(line), "GC-S3 %s", ssid[0] ? ssid : "Disconnected"); text(0, line);
        std::snprintf(line, sizeof(line), "IP %s", ip[0] ? ip : "unavailable"); text(1, line);
        std::snprintf(line, sizeof(line), "GC-C3 %s", linked && peer.wifi ? peer.ssid : "Disconnected"); text(3, line);
        std::snprintf(line, sizeof(line), "IP %s", linked && peer.wifi ? peer.ip : "unavailable"); text(4, line);
    } else if (page == 1) {
        text(0, pinned ? "Updating firmware" : "Firmware updates");
        std::snprintf(line, sizeof(line), "GC-S3  %s", esp_app_get_description()->version); text(1, line);
        std::snprintf(line, sizeof(line), "GC-C3  %s", linked ? peer.version : "Disconnected"); text(2, line);
        text(3, otaState());
        if (pinned) {
            char target[32]; updateTarget(target, sizeof(target));
            if (!linked) std::snprintf(line, sizeof(line), "GC-C3 reconnecting");
            else if (std::strcmp(peer.version, target)) std::snprintf(line, sizeof(line), "%s", peer.busy ? "GC-C3 updating" : "Waiting for GC-C3");
            else std::snprintf(line, sizeof(line), "GC-S3 %u%%", updateProgress.load());
        } else std::snprintf(line, sizeof(line), "%u%%  Allow OTA: %s", updateProgress.load(), allowUpdate ? "Yes" : "No");
        text(4, line);
    } else if (setup && setupPhase < 30000000) {
        text(0, "Join setup Wi-Fi");
        text(1, "GrindControllerS3");
        std::snprintf(line, sizeof(line), "Pass: %s", hotspotPassword()); text(2, line);
        text(3, "Then scan QR"); text(4, "for setup sign-in");
    } else {
        std::snprintf(line, sizeof(line), "https://%s", setup ? "192.168.4.1" : ip); text(0, line);
        text(1, "User: owner");
        passwordLines(setup ? setupPassword() : ownerPassword());
    }
    flush();
}

const char* displayFontName() { return fonts::all[activeFont()].name; }
bool displayFontPreview() { return previewFonts; }
bool configureDisplay(const char* name, bool preview) {
    if (!controller) return false;
    unsigned chosen = 3;
    for (unsigned i = 0; i < 3; ++i) if (!std::strcmp(name, fonts::all[i].key)) chosen = i;
    if (chosen == 3) return false;
    if (!preview) {
        nvs_handle_t store;
        if (nvs_open("grind_ui", NVS_READWRITE, &store) != ESP_OK) return false;
        const bool saved = nvs_set_u8(store, "font", chosen) == ESP_OK && nvs_commit(store) == ESP_OK;
        nvs_close(store);
        if (!saved) return false;
    }
    selectedFont = chosen;
    previewSince = esp_timer_get_time() / 1000;
    previewFonts = preview;
    return true;
}
} // namespace grind
