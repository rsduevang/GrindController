`qrcodegen.c` and `qrcodegen.h` are the unmodified C QR encoder from
[Project Nayuki, tag v1.8.0](https://github.com/nayuki/QR-Code-generator/tree/v1.8.0/c).
The MIT license and copyright notice are retained in each file.

The setup URL encoder is limited to version 6 with medium or stronger error
correction. Its inverted OLED raster fills 64 pixels including a four-module
quiet border. CI independently decodes that exact raster. Physical phone-camera
acceptance is required when the presentation changes.

`eff_large_wordlist.txt` is the Electronic Frontier Foundation's
[Long Wordlist](https://www.eff.org/files/2016/07/18/eff_large_wordlist.txt),
retrieved 27 December 2026, SHA-256
`addd35536511597a02fa0a9ff1e5284677b8883b83e986e43f15a3db996b903e`.
EFF licenses its material under [CC BY 4.0 International](https://www.eff.org/copyright).
`password_words.h` adapts that list into a C++ table: four entries longer than
nine letters are omitted to keep the generated phrases within two OLED lines;
7,772 words remain. No endorsement by EFF is implied.
