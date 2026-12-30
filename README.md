# GrindController

An ESP32 controller for pour-over coffee, designed to fit beneath a **Rancilio Rocky SD doserless grinder**. Weigh the water or the beans first. The display calculates the other quantity from your recipe.

**Project status — early prototype.** The [milestones](https://github.com/rsduevang/GrindController/milestones) and [issues](https://github.com/rsduevang/GrindController/issues) track the build. Start with [USB board diagnostics](diagnostics/) for the bare S3 and C3, then install the [signed OTA development firmware](firmware/). Production firmware, enclosure verification and motor approval are pending.

## iPhone certificate download

Open the **[S3 web page](https://gc-s3.local/)** in Safari while connected to the same Wi-Fi, then tap **Download certificate for iPhone / iPad**. You can also use the **[direct S3 profile download](https://gc-s3.local/iphone.mobileconfig)**.

Install it under **Settings → Profile Downloaded → Install**. Then open **Settings → General → About → Certificate Trust Settings** and enable full trust for **GrindController Local CA**. Compare the certificate fingerprint with the OLED's **Settings → Web access → Certificate trust** screen before enabling trust. [Apple's installation guide](https://support.apple.com/en-us/102400) · [Apple's trust guide](https://support.apple.com/en-us/102390).

The S3 serves its current public certificate only. The profile contains no passwords, private keys or device-management enrollment. **[Android / Windows certificate](https://gc-s3.local/ca.crt)**.

## Split enclosure and wiring

**New battery-scale revision:** [layout preview](hardware/rocky-sd/revision-b/) · [BACK/CONFIRM button test-print kit](hardware/rocky-sd/interface/buttons/) · [parts and USB-C power plan](hardware/rocky-sd/power/) · [JLCPCB carrier boards](hardware/rocky-sd/pcb/). The full housing and direct existing-hole grinder mount remain under development; the older STL kit below does not include them.

![Coffee scale on the left and separate water scale on the right](hardware/rocky-sd/Rocky.jpg)

[Split PETG enclosure](hardware/rocky-sd/) · [Wiring diagrams and pin map](hardware/rocky-sd/wiring/) · [Scale electronics](hardware/rocky-sd/wiring/scales.svg) · [Grinder interface concept](hardware/rocky-sd/wiring/grinder.svg)

## Wiring diagrams

### Wireless water scale

The left ESP32-S3 reads coffee and controls the interface. The right ESP32-C3 reads water and needs only its own USB-C power lead. The planned ESP-NOW link needs no router or cable between scales. [Firmware and pairing tests](https://github.com/rsduevang/GrindController/issues/15) are pending.

[Printer settings for all parts](hardware/rocky-sd/#printer-settings) · [Print kit](hardware/rocky-sd/Rocky-fit.zip) · [USB-C test piece](hardware/rocky-sd/usb_check.stl) · [Water housing interior](hardware/rocky-sd/water-open.jpg)

[![Scale and control wiring](hardware/rocky-sd/wiring/scales.png)](hardware/rocky-sd/wiring/scales.png)

### Rocky SD factory button and relay

**Concept for review only.** The motor interface still needs independent shutdown and restart protection. See the [design notes](hardware/rocky-sd/wiring/).

[![Factory switch and relay concept](hardware/rocky-sd/wiring/grinder.png)](hardware/rocky-sd/wiring/grinder.png)

## Manual grinding

The Rocky SD’s original grind button must work with the scale assembly fitted or removed, even if the controller is unplugged, powered off, starting up or unable to read a scale. No menu selection or software permission is required for manual grinding. Keep the button directly accessible with the grounds cup in place.

With automatic dosing idle, hold to grind and release to stop. If both controls request grinding, the motor can keep running until both requests end. The factory button is not an emergency stop. See [manual control tests](https://github.com/rsduevang/GrindController/issues/10) and the [interface review](hardware/rocky-sd/wiring/).

## How a brew works

Choose a recipe with the push encoder. The proposed default is **60 g of dry coffee per litre of brew water**. The split prototype weighs coffee on the left and water on the right. Tare each platform independently.

| Start with | What you weigh | What the display shows |
| --- | ---: | ---: |
| Water | 500 g | 30.0 g coffee |
| Water | 623.5 g | 37.4 g coffee |
| Beans | 37.2 g | 620 g water |

### Water first

1. Tare the empty water vessel on the right. Add water away from the grinder and return the vessel to the scale.
2. Confirm the stable reading to save the coffee target.
3. Tare the grounds cup on the left. The saved target stays on screen.
4. Press again to start dosing from the hopper. Press the encoder once to cancel automatic dosing. A held factory button can still run the motor.

### Beans first

1. On the left, tare a dry cup and add beans. The display updates the amount of water as you weigh.
2. Confirm the reading. Transfer the measured beans to the empty hopper.
3. Use the saved water target to weigh the brew water. Grind the pre-weighed batch separately. Some grounds may stay in the grinder, so the controller should never keep running to recover a missing fraction of a gram.

### Recipe math

For this calculation, 1,000 g of input water counts as one litre. The recipe uses water poured into the brewer, before absorption by the grounds.

- Coffee (g) = water (g) × ratio (g/L) ÷ 1,000
- Water (g) = coffee (g) × 1,000 ÷ ratio (g/L)

Keep full precision until display. Changing the recipe to 65 g/L makes the same 500 g of water call for 32.5 g of coffee.

## Fitting the Rocky SD

[Rancilio’s Home Line catalogue, p. 18](https://www.ranciliogroup.com/app/uploads/2019/09/2022_Rancilio_Homeline_Catalogue_ENG.pdf#page=10) lists **120 × 250 × 350 mm** (width × depth × height) and **7 kg** for the Rocky SD. These are overall dimensions. The foot positions and usable space below the chute must be measured on the actual grinder.

The grinder stays on its own feet. The left housing replaces its tray and rests on the counter. A separate weighing platform under the chute carries only the cup and its contents. The cup must clear the fork and chute, even when full. Keep the display visible and the encoder accessible from the front.

Start with a full-size cardboard mock-up and the grinder unplugged. Check cup removal, tray access, hopper clearance and cable routing. Check that the water vessel sits freely on the separate right platform.

## Language / Sprog

The [language module](include/Language.h) supports **Dansk** and **English**. On first boot the planned menu offers both, with Dansk highlighted. To change it later, open **Indstillinger → Sprog** or **Settings → Language**. Turn to preview, press to save or go back to cancel. A dose of 37.2 g appears as **37,2 g** in Danish. The recipe stays unchanged.

[Issue #14](https://github.com/rsduevang/GrindController/issues/14) tracks physical encoder, font and ESP32 storage integration. Run the host test with a simulated preferences store from the repository root.

```sh
g++ -std=c++11 -Wall -Wextra -Werror tests/language.cpp -o /tmp/grind-language-test && /tmp/grind-language-test
```

## Prototype hardware

One-shop bench build from [Ardustore](https://ardustore.dk/). Indicative prices in DKK including VAT, excluding delivery. Check current prices, connector variants and dimensions before ordering.

| Qty | Part | DKK |
| ---: | --- | ---: |
| 1 | [ESP32-S3 N16R8, 3810](https://ardustore.dk/produkt/esp32-s3-n16r8-wifi-bluetooth-ble-5-0-rgb-udviklingsboard) with RGB LED for simulated runs | 95 |
| 1 | [1.3″ 128 × 64 OLED with EC11 push encoder, 6081](https://ardustore.dk/produkt/display-oled-ec11-rotary-ecoder-module) | 95 |
| 1 | [ESP32-C3 Super Mini Plus](https://ardustore.dk/produkt/esp32-c3-super-mini-plus-rgb-ble5-udviklingsboard) for the right scale | 85 |
| 2 | [HX711 amplifier, 3291](https://ardustore.dk/produkt/hx711-vaegtsensor-vejecelle-module) | 50 |
| 2 | [YZC-133 10 kg load cell](https://ardustore.dk/produkt-kategori/arduino-esp32-store/arduino-pi-moduler/sensor-moduler/vaegt-vejeceller) for evaluation | 100 |
| 1 pack | [Dupont jumpers](https://ardustore.dk/produkt/dupont-breadboard-kabel), female to female for male headers | ~23 |
| 2 | [USB-A to USB-C data cable, 5622](https://ardustore.dk/produkt/usb-a-usb-c-datakabel-30cm) for separate USB power and programming | 30 |
| | **Estimated electronics total** | **478** |

The subtotal uses the original price estimates and excludes USB power adapters, mounting materials and the motor interface.

The integrated monochrome panel saves space. The listing says SSD1106 while its sample uses SH1106. Verify the driver, dimensions and Danish glyphs before making the front panel. Check header fit and provide a shared 3.3 V and ground connection. Soldering or extra headers may be needed.

Only the tray and vessel should load the sensor. Test repeatability with known masses near 30 g and with a full vessel. If small doses are unreliable, evaluate a lower-capacity cell sized for the heaviest loaded tray. The 10 kg rating alone says nothing about dosing accuracy.

Allow separately for a rigid base, removable tray, spacers, fasteners, non-slip feet, reference weights and soldering supplies. Final power and motor hardware depend on [the integration review](https://github.com/rsduevang/GrindController/issues/10).

**Weight dosing** uses the net weight of grounds in the cup. Test early shutoff to account for coffee still falling after the motor stops. **Timed dosing** uses a measured grind rate at the chosen setting or a directly selected duration. Recalibrate when beans or grind settings change. A scale fault must stop weight dosing without switching to timed operation.

## Build order

| Milestone | Work | Completion check |
| --- | --- | --- |
| [v0.0.2 · Secure OTA updates](https://github.com/rsduevang/GrindController/milestone/5) | [Provision and test signed OTA on S3 and C3](https://github.com/rsduevang/GrindController/issues/16). This precedes v0.1. | Both boards update to a trusted release and reject invalid or unauthorized updates. |
| [v0.1 · Recipe calculator](https://github.com/rsduevang/GrindController/milestone/1) | [Measure vessels](https://github.com/rsduevang/GrindController/issues/1) → [mock up the base](https://github.com/rsduevang/GrindController/issues/13). In parallel, [set up PlatformIO](https://github.com/rsduevang/GrindController/issues/2) → [test the maths](https://github.com/rsduevang/GrindController/issues/3). | Both examples pass automated tests and the proposed layout fits. |
| [v0.2 · Working scale and menu](https://github.com/rsduevang/GrindController/milestone/2) | [Calibrate the scale](https://github.com/rsduevang/GrindController/issues/4), [build the menu](https://github.com/rsduevang/GrindController/issues/5), [add firmware update permission](https://github.com/rsduevang/GrindController/issues/17), [add a brew strength adjustment](https://github.com/rsduevang/GrindController/issues/21) and [combine the workflows](https://github.com/rsduevang/GrindController/issues/6). | Swapping containers preserves the target without starting a grind. |
| [v0.3 · Simulated grinding](https://github.com/rsduevang/GrindController/milestone/3) | [Test stop and fault handling](https://github.com/rsduevang/GrindController/issues/7), [timing](https://github.com/rsduevang/GrindController/issues/8) and [weight cutoff](https://github.com/rsduevang/GrindController/issues/9). | The LED turns off on stop, timeout or a required sensor fault and stays off after reset. |
| [v0.4 · Local web interface and coffee usage](https://github.com/rsduevang/GrindController/milestone/6) | [Manage recipes from an authenticated local browser](https://github.com/rsduevang/GrindController/issues/18) and [track coffee ground over time](https://github.com/rsduevang/GrindController/issues/20). | Browser and OLED share recipe data, and simulated doses produce durable daily, weekly, yearly and all-time totals. |
| [v1.0 · Grinder integration](https://github.com/rsduevang/GrindController/milestone/4) | [Review the Rocky SD interface](https://github.com/rsduevang/GrindController/issues/10), [measure real doses](https://github.com/rsduevang/GrindController/issues/11) and [publish the build guide](https://github.com/rsduevang/GrindController/issues/12). | A repeatable build and measured results are available for the tested machine. |

## Safety boundary

Keep the motor disconnected from the prototype through v0.3. Confirming a measurement must never start the grinder. Require a deliberate start, a runtime limit and no automatic restart after a fault or power loss.

Before powered integration, have a qualified professional review the actual grinder controls, motor switching, independent shutdown, spill protection and enclosure. Preserve factory safeguards and access to the power disconnect.
