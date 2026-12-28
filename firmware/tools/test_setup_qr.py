"""Independently decode synthetic OLED setup QR fixtures; no device secrets."""
from PIL import Image
import zxingcpp

fixtures = {
    "/tmp/grind-normal-qr.pgm": "https://gc-s3.local/#u=owner&p=maple-river-lantern-coffee42&s=owner",
    "/tmp/grind-setup-long.pgm": "https://192.168.4.1/#u=owner&p=abandoned-abdominal-abrasives-absorbent99&s=setup",
    "/tmp/grind-setup-qr.pgm": "https://192.168.4.1/#u=owner&p=maple-river-lantern-coffee42&s=setup",
    "/tmp/grind-setup-escaped.pgm": "https://192.168.4.1/#u=owner&p=Abc%3Bdef%5Cghi&s=setup",
}
for path, expected in fixtures.items():
    image = Image.open(path)
    decoded = zxingcpp.read_barcode(image.resize((image.width * 8, image.height * 8), Image.Resampling.NEAREST))
    assert decoded and decoded.text == expected, f"QR decoding failed: {path}"
print("Inverted enlarged setup QR decoded: HTTPS URL, user, pass, case and escaping verified")
