#include "device.h"
#include "ui.h"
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
uint8_t setupQr[setupQrBufferSize]{};
bool setupQrReady = false;
UiView qrView = UiView::text;
uint8_t lastScreen[1024]{};
bool drawn = false;

std::atomic<unsigned> selectedFont{0}, confirmedFont{0};
std::atomic<bool> previewFonts{false};
std::atomic<uint32_t> previewSince{0};
const fonts::Font* drawingFont = &fonts::all[0];

unsigned activeFont() { return selectedFont; }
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
    (void)width;
    int cursor = 0;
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
    if(drawn && !std::memcmp(screen,lastScreen,sizeof(screen)))return;
    for (unsigned row = 0; row < 8; ++row) {
        uint8_t command[] = {0, static_cast<uint8_t>(0xb0 | row), 2, 0x10};
        if (write(command, sizeof(command)) != ESP_OK) return;
        uint8_t data[129];
        data[0] = 0x40;
        std::memcpy(data + 1, screen + row * 128, 128);
        if (write(data, sizeof(data)) != ESP_OK) return;
    }
    std::memcpy(lastScreen,screen,sizeof(screen)); drawn=true;
}

void drawLoginQr(bool setup) {
    text(0,setup?"Setup QR":"Web login",64);
    text(1,"Scan to",64); text(2,"sign in",64);
    text(4,"Hold: Back",64);
    for(int y=0;y<64;++y)for(int x=64;x<128;++x)
        if(setupQrPixel(setupQr,x-64,y))screen[(y/8)*128+x]|=1<<(y%8);
}
void wrapped(unsigned first, const char* value, unsigned count) {
    char line[96]{}; size_t length=0;
    while(*value && count) {
        const char* start=value; nextCharacter(value); const size_t bytes=value-start;
        std::memcpy(line+length,start,bytes); line[length+bytes]=0;
        if(length && textWidth(line)>128) { line[length]=0; text(first++,line); --count; length=0; }
        std::memcpy(line+length,start,bytes); length+=bytes; line[length]=0;
    }
    if(length && count)text(first,line);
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
        if (nvs_get_u8(store, "font", &font) == ESP_OK && font < 3) selectedFont = confirmedFont = font;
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
    const uint64_t now=esp_timer_get_time();
    if(!controller || !address || now<nextDraw)return;
    nextDraw=now+150000;
    std::memset(screen,0,sizeof(screen)); drawingFont=&fonts::all[activeFont()];
    PeerStatus peer; const bool linked=peerSnapshot(peer);
    char ssid[33],ip[16],line[96]; networkIdentity(ssid,sizeof(ssid),ip,sizeof(ip));
    if(updateScreenActive()) {
        text(0,"Updating firmware");
        std::snprintf(line,sizeof(line),"GC-S3 %s",esp_app_get_description()->version);text(1,line);
        std::snprintf(line,sizeof(line),"GC-C3 %s",linked?peer.version:"Disconnected");text(2,line);
        text(3,otaState()); char target[32];updateTarget(target,sizeof(target));
        if(!linked)text(4,"GC-C3 reconnecting");
        else if(std::strcmp(peer.version,target))text(4,peer.busy?"GC-C3 updating":"Waiting for GC-C3");
        else { std::snprintf(line,sizeof(line),"GC-S3 %u%%",updateProgress.load());text(4,line); }
        flush();return;
    }
    UiFrame frame; menuFrame(frame);
    const bool qr=frame.view==UiView::qrNormal || frame.view==UiView::qrSetup;
    if(!qr && qrView!=UiView::text) { eraseSecret(setupQr,sizeof(setupQr));qrView=UiView::text;setupQrReady=false; }
    if(qr) {
        const bool setup=frame.view==UiView::qrSetup;
        if(qrView!=frame.view) {
            setupQrReady=encodeLoginQr(setup?"https://192.168.4.1/":normalBrowserUrl(),"owner",setup?setupPassword():ownerPassword(),setup?"setup":"owner",setupQr);
            qrView=frame.view;
        }
        if(setupQrReady)drawLoginQr(setup);else {text(0,"QR unavailable");text(2,"Open User / Pass");text(4,"Hold: Back");}
    } else if(frame.view==UiView::accessNormal || frame.view==UiView::accessSetup) {
        const bool setup=frame.view==UiView::accessSetup;
        text(0,setup?"https://192.168.4.1":normalBrowserUrl());text(1,"User: owner");
        passwordLines(setup?setupPassword():ownerPassword());
    } else if(frame.view==UiView::hotspot) {
        text(0,setupHotspot()?"Setup Wi-Fi open":"Setup Wi-Fi closed");text(1,deviceName);
        std::snprintf(line,sizeof(line),"Pass: %s",hotspotPassword());text(2,line);
        text(3,"Then open setup QR");text(4,"Hold: Back");
    } else if(frame.view==UiView::networkS3 || frame.view==UiView::networkC3) {
        const bool self=frame.view==UiView::networkS3;
        text(0,self?"GC-S3 Wi-Fi":"GC-C3 Wi-Fi");
        wrapped(1,self?(ssid[0]?ssid:"Disconnected"):(linked&&peer.wifi?peer.ssid:"Disconnected"),2);
        std::snprintf(line,sizeof(line),"IP %s",self?(ip[0]?ip:"Unavailable"):(linked&&peer.wifi?peer.ip:"Unavailable"));text(3,line);text(4,"Hold: Back");
    } else if(frame.view==UiView::versions) {
        text(0,"Device / firmware");
        std::snprintf(line,sizeof(line),"GC-S3 %s",esp_app_get_description()->version);text(1,line);
        std::snprintf(line,sizeof(line),"GC-C3 %s",linked?peer.version:"Disconnected");text(2,line);
        text(3,otaState());text(4,"Hold: Back");
    } else if(frame.view==UiView::certificate) {
        const char* fingerprint=ownerCaFingerprint();
        if(fingerprint[0]) {text(0,"Local CA SHA256");for(unsigned row=0;row<4;++row){std::snprintf(line,sizeof(line),"%.16s",fingerprint+row*16);text(row+1,line);}}
        else {text(0,"Local HTTPS");text(1,"gc-s3.local");text(2,"Trust CA on devices");text(3,"Provision from PC");text(4,"Hold: Back");}
    } else for(unsigned row=0;row<5;++row)text(row,frame.lines[row]);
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
    if(!preview)confirmedFont=chosen;
    selectedFont = chosen;
    previewSince = esp_timer_get_time() / 1000;
    previewFonts = preview;
    return true;
}
void cancelDisplayPreview() { selectedFont=confirmedFont.load();previewFonts=false; }
} // namespace grind
