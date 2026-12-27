#pragma once

#include <cstdio>
#include <cstring>
#include "vendor/qrcodegen.h"

namespace grind {
constexpr unsigned setupQrMaxVersion = 4;
constexpr unsigned setupQrBufferSize = qrcodegen_BUFFER_LEN_FOR_VERSION(setupQrMaxVersion);

// Current setup credentials use letters and a hyphen. Escape reserved Wi-Fi
// field characters as well, so future credential formats remain safe to scan.
inline bool encodeSetupQr(const char* ssid, const char* password, uint8_t* result) {
    char payload[160]{};
    size_t used = 0;
    auto append = [&](const char* value, bool escape) {
        for (; *value; ++value) {
            if (escape && std::strchr("\\;,:\"", *value)) {
                if (used + 1 >= sizeof(payload)) return false;
                payload[used++] = '\\';
            }
            if (used + 1 >= sizeof(payload)) return false;
            payload[used++] = *value;
        }
        payload[used] = 0;
        return true;
    };
    uint8_t scratch[setupQrBufferSize]{};
    const bool encoded = append("WIFI:T:WPA;S:", false) && append(ssid, true) &&
        append(";P:", false) && append(password, true) && append(";;", false) &&
        qrcodegen_encodeText(payload, scratch, result, qrcodegen_Ecc_MEDIUM,
                            1, setupQrMaxVersion, qrcodegen_Mask_AUTO, true);
    // Neither payload nor scratch is logged or persisted.
    auto* clear = reinterpret_cast<volatile char*>(payload);
    for (size_t i = 0; i < sizeof(payload); ++i) clear[i] = 0;
    auto* clearScratch = static_cast<volatile uint8_t*>(scratch);
    for (size_t i = 0; i < sizeof(scratch); ++i) clearScratch[i] = 0;
    return encoded;
}
} // namespace grind
