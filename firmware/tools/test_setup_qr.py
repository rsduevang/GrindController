"""Independently decode synthetic OLED setup QR fixtures; no device secrets."""
from PIL import Image
import zxingcpp

fixtures = {
    "/tmp/grind-setup-qr.pgm": "WIFI:T:WPA;S:GrindControllerS3;P:Abadefihok-lumoparise;;",
    "/tmp/grind-setup-escaped.pgm": r"WIFI:T:WPA;S:Setup\:Test;P:Abc\;def\\ghi;;",
}
for path, expected in fixtures.items():
    image = Image.open(path)
    decoded = zxingcpp.read_barcode(image.resize((image.width * 8, image.height * 8), Image.Resampling.NEAREST))
    assert decoded and decoded.text == expected, f"QR decoding failed: {path}"
print("Setup QR decoded: SSID, WPA security, exact password case and escaping verified")
