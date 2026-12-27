#include "src/setup_qr.h"
#include <cassert>
#include <cstdio>

int main() {
    uint8_t qr[grind::setupQrBufferSize]{};
    // Test credentials only; never use an owner's password in CI fixtures.
    assert(grind::encodeSetupQr("GrindControllerS3", "Abadefihok-lumoparise", qr));
    const int size = qrcodegen_getSize(qr);
    assert(size + 8 <= 64);
    FILE* image = std::fopen("/tmp/grind-setup-qr.pgm", "wb");
    assert(image);
    std::fprintf(image, "P5\n64 64\n255\n");
    const int origin = (64 - size) / 2;
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            std::fputc(qrcodegen_getModule(qr, x - origin, y - origin) ? 0 : 255, image);
        }
    }
    std::fclose(image);
    assert(grind::encodeSetupQr("Setup:Test", "Abc;def\\ghi", qr));
    image = std::fopen("/tmp/grind-setup-escaped.pgm", "wb");
    assert(image);
    const int escapedSize = qrcodegen_getSize(qr);
    std::fprintf(image, "P5\n%d %d\n255\n", escapedSize + 8, escapedSize + 8);
    for (int y = -4; y < escapedSize + 4; ++y)
        for (int x = -4; x < escapedSize + 4; ++x)
            std::fputc(qrcodegen_getModule(qr, x, y) ? 0 : 255, image);
    std::fclose(image);
    return 0;
}
