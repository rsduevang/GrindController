#include "src/setup_qr.h"
#include <cassert>
#include <cstdio>

void fixture(const char* path, const char* password, bool normal=false) {
    uint8_t qr[grind::setupQrBufferSize]{};
    assert(normal ? grind::encodeLoginQr("https://gc-s3.local/","owner",password,"owner",qr) : grind::encodeSetupQr(password, qr));
    assert(qrcodegen_getSize(qr) + 8 <= 64);
    FILE* image = std::fopen(path, "wb");
    assert(image);
    std::fprintf(image, "P5\n64 64\n255\n");
    for (unsigned y = 0; y < 64; ++y)
        for (unsigned x = 0; x < 64; ++x)
            std::fputc(grind::setupQrPixel(qr, x, y) ? 255 : 0, image);
    std::fclose(image);
}

int main() {
    fixture("/tmp/grind-normal-qr.pgm", "maple-river-lantern-coffee42", true);
    // Synthetic credentials only; decode the actual inverted OLED raster.
    fixture("/tmp/grind-setup-qr.pgm", "maple-river-lantern-coffee42");
    fixture("/tmp/grind-setup-escaped.pgm", "Abc;def\\ghi");
    fixture("/tmp/grind-setup-long.pgm", "abandoned-abdominal-abrasives-absorbent99");
    return 0;
}
