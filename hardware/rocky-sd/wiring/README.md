# Rocky SD · wireless split wiring

**Battery revision:** see the [new power architecture](../power/). Future docking adds isolated, protected **5 V / GND power contacts**, powered only by upstream coffee USB. Data remains wireless. The independently USB-powered wiring below describes the earlier prototype. The extra OLED BACK/CONFIRM inputs are reserved in the [interface plan](../interface/) and are not yet wired or enabled in firmware.

[01 · Scale wiring](scales.svg)  |  [02 · Relay and original switch](grinder.svg)  |  [Split enclosure](../)

Proposed connections for the ESP32-S3 N16R8 and ESP32-C3 Super Mini Plus. Verify the actual board labels and electrical ratings before powering up. This pin assignment is for the planned firmware. The current language module does not configure any GPIO.

![Scale and control wiring](scales.png)

| Board and GPIO | Direction at ESP | Destination |
| --- | --- | --- |
| S3 • 4 / 5 | In / out | Coffee HX711 DT / SCK |
| C3 • 4 / 5 | In / out | Water HX711 DT / SCK inside the right scale |
| S3 • 8 / 9 | Bidirectional / clock | OLED SDA / SCL |
| S3 • 10 / 11 / 12 | Inputs | EC11 A / B / push |
| S3 • 14 | Output | Future active-high grind request. Leave disconnected on the bench |

## Low-voltage build

1. Keep the grinder unplugged and separate. With USB power removed, connect the left HX711 and OLED/encoder to S3 3V3 and GND. Connect the right HX711 to C3 3V3 and GND. Do not join the boards by wire. Match GPIO labels rather than physical header positions. Keep all pull-ups at 3.3 V. Use only a compatible HX711 board. If VCC and VDD are separate, check that board's supply requirements.
2. Connect each four-wire full bridge to its own HX711 channel A by function. Use the cell data sheet to identify excitation and differential signal pairs. Wire colours vary. Keep analog leads short, with strain relief on the stationary base and slack at the moving end.
3. Power each board via its own USB-C input. No external data or ground lead links the modules. The former J1 cable is removed. S3 GPIO 6 and 7 are free. The HX711 boards use separate local 3.3 V supplies.
4. Check for shorts. Power by USB and test each sensor independently when firmware is available. Tare both. Place a known mass on the left, then the right. Confirm the correct reading changes and the unloaded side stays near zero. Store separate calibration factors. Simulate stale data, removal and reset with the motor disconnected. Inhibit automatic dosing on a required sensor fault. Require a deliberate new start.
5. Check the display address, pull-ups and encoder polarity. The integrated panel has separate A, B and push lines. The optional RGB connections are unused. Use the board LED to test simulated output.

## ESP-NOW link • planned firmware

Use paired encrypted unicast on a common channel. Send fresh weight, stability, sensor status, session and sequence at up to 10 Hz. Accept only the configured peer. Use application acknowledgements and command IDs for remote tare and calibration. Store calibration locally. Never accept a radio start command.

After 1 second without a fresh valid sample, display “Ingen forbindelse” / “Disconnected”, discard the live water reading and block confirmation that needs it. Require a fresh stable reading after reconnection. Keep a previously confirmed coffee target on the S3. Local coffee and timer modes remain available. No automatic start on recovery.

[Implementation and tests #15](https://github.com/rsduevang/GrindController/issues/15) · [Espressif ESP-NOW](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/network/esp_now.html) · [C3 pinout](https://ardustore.dk/wp-content/uploads/2026/04/ESP32-C3-Super-Mini-Plus-RGB-BLE5-Udviklingsboard-Datasheet.pdf#page=2)

## Grinder interface · review only

![Grind request, original button and relay contact](grinder.png)

The factory diagram shows IG (main switch), PS (grinding button) and MT (motor). K1 is a proposed addition. The dashed enclosure in the original schematic identifies PS, not an isolated logic input. Treat the button wiring as mains. Never connect either button terminal to the ESP32, J2 or logic ground. Keep the relay and all mains wiring outside the PETG scale housings.

The two parallel paths implement manual OR automatic grinding. With K1 open, PS retains normal operation. While K1 is closed, releasing PS cannot stop the grinder. While PS is held, opening K1 cannot stop it. A welded contact can defeat software stop. An independent means of shutdown must remain accessible.

J2 shows the coil pair only. A two-pin connector cannot detect an unplug/replug event. If the driver stays asserted, reconnecting J2 or restoring grinder power could restart the motor. The final design needs a monitored interlock that drops the automatic enable on disconnection, power loss or fault and requires a fresh start. Its circuit is deliberately unresolved. A pull-down alone cannot provide this function. Do not energize this interface.

Before integration, have a qualified appliance technician verify the exact machine revision, motor load and inrush, relay contact rating and coil isolation, DC driver, suppression, protective earth, enclosure, strain relief, independent shutdown and restart prevention. [Issue #10](https://github.com/rsduevang/GrindController/issues/10) tracks this review.

## References

- [Rancilio Rocky SD manual, page 25, SE_1450/--](https://cafeunion.com/uploads/documents/product_fr_1637009128.pdf#page=25)
- [Espressif S3 development kit header tables](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp-dev-kits-en-master-esp32s3.pdf#page=10)
- [HX711 board](https://ardustore.dk/produkt/hx711-vaegtsensor-vejecelle-module) and [OLED with EC11](https://ardustore.dk/produkt/display-oled-ec11-rotary-ecoder-module)
- [Omron relay safety precautions](https://components.omron.com/eu-en/ds_related_pdf/K337-E1.pdf)
