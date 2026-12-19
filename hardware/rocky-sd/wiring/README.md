# Rocky SD · split wiring

[01 · Scale wiring](scales.svg)  |  [02 · Relay and original switch](grinder.svg)  |  [Split enclosure](../)

Proposed connections for the ESP32-S3 N16R8. Verify the actual board labels and electrical ratings before powering up. This pin assignment is for the planned firmware. The current language module does not configure any GPIO.

![Scale and control wiring](scales.png)

| ESP32-S3 | Direction at ESP | Destination |
| --- | --- | --- |
| 4 / 5 | In / out | Coffee HX711 DT / SCK |
| 6 / 7 | In / out | Water HX711 DT / SCK through J1 pins 3 / 4 |
| 8 / 9 | Bidirectional / clock | OLED SDA / SCL |
| 10 / 11 / 12 | Inputs | EC11 A / B / push |
| 14 | Output | Future active-high grind request. Leave disconnected on the bench |

## Low-voltage build

1. Keep the grinder unplugged and separate. With USB power removed, distribute 3V3 and GND to both HX711 boards and the OLED/encoder. Match GPIO labels rather than physical header positions. Keep all pull-ups at 3.3 V. Use only a compatible HX711 board. If VCC and VDD are separate, check that board's supply requirements.
2. Connect each four-wire full bridge to its own HX711 channel A by function. Use the cell data sheet to identify excitation and differential signal pairs. Wire colours vary. Keep analog leads short, with strain relief on the stationary base and slack at the moving end.
3. Put the water amplifier inside the right housing. Use a short keyed four-core J1 lead. Assign 1 to 3V3, 2 to ground, 3 to data and 4 to clock at both ends. Check continuity by contact number with power removed. Mating faces can appear mirrored. Keep J1 mechanically incompatible with the grinder connector. The CAD cable openings still need checking against the actual plugs.
4. Check for shorts. Power by USB and test each sensor independently when firmware is available. Tare both. Place a known mass on the left, then the right. Confirm the correct reading changes and the unloaded side stays near zero. Store separate calibration factors. Simulate stale data, removal and reset with the motor disconnected. Inhibit automatic dosing on a required sensor fault. Require a deliberate new start.
5. Check the display address, pull-ups and encoder polarity. The integrated panel has separate A, B and push lines. The optional RGB connections are unused. Use the board LED to test simulated output.

## Grinder interface · review only

![Grind request, original button and relay contact](grinder.png)

The factory diagram shows IG (main switch), PS (grinding button) and MT (motor). K1 is a proposed addition. The dashed enclosure in the original schematic identifies PS, not an isolated logic input. Treat the button wiring as mains. Never connect either button terminal to the ESP32, J1, J2 or logic ground. Keep the relay and all mains wiring outside the PETG scale housings.

The two parallel paths implement manual OR automatic grinding. With K1 open, PS retains normal operation. While K1 is closed, releasing PS cannot stop the grinder. While PS is held, opening K1 cannot stop it. A welded contact can defeat software stop. An independent means of shutdown must remain accessible.

J2 shows the coil pair only. A two-pin connector cannot detect an unplug/replug event. If the driver stays asserted, reconnecting J2 or restoring grinder power could restart the motor. The final design needs a monitored interlock that drops the automatic enable on disconnection, power loss or fault and requires a fresh start. Its circuit is deliberately unresolved. A pull-down alone cannot provide this function. Do not energize this interface.

Before integration, have a qualified appliance technician verify the exact machine revision, motor load and inrush, relay contact rating and coil isolation, DC driver, suppression, protective earth, enclosure, strain relief, independent shutdown and restart prevention. [Issue #10](https://github.com/rsduevang/GrindController/issues/10) tracks this review.

## References

- [Rancilio Rocky SD manual, page 25, SE_1450/--](https://cafeunion.com/uploads/documents/product_fr_1637009128.pdf#page=25)
- [Espressif S3 development kit header tables](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp-dev-kits-en-master-esp32s3.pdf#page=10)
- [HX711 board](https://ardustore.dk/produkt/hx711-vaegtsensor-vejecelle-module) and [OLED with EC11](https://ardustore.dk/produkt/display-oled-ec11-rotary-ecoder-module)
- [Omron relay safety precautions](https://components.omron.com/eu-en/ds_related_pdf/K337-E1.pdf)
