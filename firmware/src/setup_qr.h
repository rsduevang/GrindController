#pragma once

#include <cstring>
#include "vendor/qrcodegen.h"

namespace grind {
constexpr unsigned setupQrMaxVersion = 6;
constexpr unsigned setupQrBufferSize = qrcodegen_BUFFER_LEN_FOR_VERSION(setupQrMaxVersion);

inline bool encodeLoginQr(const char* url, const char* user, const char* password, const char* scope, uint8_t* result) {
    // URL fragments are handled by the browser and are not sent in HTTP paths,
    // query strings, server logs or referrers. The sign-in shell clears it.
    char payload[224]{};
    if(std::strlen(url)+std::strlen(user)+16 >= sizeof(payload))return false;
    std::strcpy(payload,url); std::strcat(payload,"#u="); std::strcat(payload,user); std::strcat(payload,"&p=");
    size_t used = std::strlen(payload);
    bool fits = true;
    constexpr char hex[] = "0123456789ABCDEF";
    for (auto* p = reinterpret_cast<const unsigned char*>(password); *p; ++p) {
        const bool plain = (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
            (*p >= '0' && *p <= '9') || std::strchr("-._~", *p);
        if (used + (plain ? 1 : 3) >= sizeof(payload)) { fits = false; break; }
        if (plain) payload[used++] = *p;
        else { payload[used++] = '%'; payload[used++] = hex[*p >> 4]; payload[used++] = hex[*p & 15]; }
    }
    payload[used] = 0;
    if(used+std::strlen(scope)+4 < sizeof(payload)) { std::strcat(payload,"&s="); std::strcat(payload,scope); }
    else fits=false;
    uint8_t scratch[setupQrBufferSize]{};
    const bool encoded = fits && qrcodegen_encodeText(payload, scratch, result,
        qrcodegen_Ecc_MEDIUM, 1, setupQrMaxVersion, qrcodegen_Mask_AUTO, true);
    auto* clear = reinterpret_cast<volatile char*>(payload);
    for (size_t i = 0; i < sizeof(payload); ++i) clear[i] = 0;
    auto* clearScratch = static_cast<volatile uint8_t*>(scratch);
    for (size_t i = 0; i < sizeof(scratch); ++i) clearScratch[i] = 0;
    return encoded;
}

inline bool encodeSetupQr(const char* password, uint8_t* result) {
    return encodeLoginQr("https://192.168.4.1/","owner",password,"setup",result);
}

inline bool setupQrPixel(const uint8_t* qr, unsigned x, unsigned y) {
    // Fill the height with nearest-neighbour modules. The four-module quiet
    // border stays dark; only the inverted QR's modules are illuminated.
    const int extent = qrcodegen_getSize(qr) + 8;
    return qrcodegen_getModule(qr, static_cast<int>(x * extent / 64) - 4,
                             static_cast<int>(y * extent / 64) - 4);
}
} // namespace grind
