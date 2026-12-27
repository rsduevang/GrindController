`qrcodegen.c` and `qrcodegen.h` are the unmodified C QR encoder from
[Project Nayuki, tag v1.8.0](https://github.com/nayuki/QR-Code-generator/tree/v1.8.0/c).
The MIT license and copyright notice are retained in each file.

The firmware limits setup codes to version 4, with medium or stronger error
correction, four modules of quiet space and crisp integer pixel scaling. Only
the setup hotspot credentials are encoded. Phone-camera readability on the
physical 128x64 OLED remains a hardware acceptance check.
