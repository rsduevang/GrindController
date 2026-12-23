# USB board diagnostics 0.0.1

Test bare boards only. Disconnect the grinder, relay, sensors, display and external supplies. GPIO 14 is unused. This firmware does not control a motor. Flashing replaces the installed program and partition table. Back up anything you need first.

## Flash one board at a time

1. Open [USB board diagnostics](https://github.com/rsduevang/GrindController/actions/workflows/diagnostics.yml), select a successful run and download the matching artifact. Unzip it. Use **s3** for ESP32-S3 N16R8 and **c3** for ESP32-C3 Super Mini Plus (4 MiB). These images are not interchangeable.
2. Connect a USB data cable to native USB (USB/OTG on dual-port S3 boards). Use a computer with Python and install the flasher with `python -m pip install esptool==4.8.1 pyserial`. Find the port using `python -m serial.tools.list_ports`.
3. In the extracted folder run just the matching command. Replace PORT with e.g. COM5 or /dev/cu.usbmodem101. If needed hold BOOT, tap RESET and release BOOT to enter download mode. Check the port again after reset.

```sh
python -m esptool --chip esp32s3 --port PORT write_flash 0x0 GrindController-diag-0.0.1-s3.bin
python -m esptool --chip esp32c3 --port PORT write_flash 0x0 GrindController-diag-0.0.1-c3.bin
```

Alternatively run `pio run -e s3 -t upload` or `pio run -e c3 -t upload` from this directory. The combined image starts at zero. Never write the standalone firmware.bin at zero.

## Read the results

Tap RESET with BOOT released. Open the serial port at 115200 with `python -m serial.tools.miniterm PORT 115200`. Reopen if USB reconnects. A report repeats every five seconds after initial scanning.

- Expect red, green, blue in sequence. Send **r** to replay and **y** only if you saw all three. Check the board revision if dark (default RGB S3 GPIO48, C3 GPIO8). Some S3 boards use GPIO38. Adjust PIXEL_PIN and rebuild only after verifying the board. USB and RESET are manual checks. Verify that RESET restarts the report and uptime.
- Press and release BOOT during normal operation (S3 GPIO0, C3 GPIO9). Send **s** for status. A fresh boot clears confirmations.
- The memory checks use a 16 KiB internal sample and on S3 a 256 KiB PSRAM sample. Flash size is detected without a destructive memory test. S3 expects 16 MiB flash and approximately 8 MiB PSRAM. C3 needs no PSRAM.
- A zero scan count is inconclusive. Place a discoverable BLE peripheral and 2.4 GHz access point nearby and reset. No login or pairing needed.
- Power both boards. ESP-NOW uses channel 1, with one diagnostic broadcast per second and an echo from the C3. Only the S3 round-trip counter proves both directions. No sensor data, credentials or motor commands. This unencrypted bench protocol is separate from production pairing. Disconnect C3 for five seconds to check S3 reports lost, then reconnect and wait for scans.
- Blue indicates initial testing, purple waiting for a peer, amber incomplete or lost, red failure, green PASS. A single board normally stays at CHECK. PASS requires both radios to detect devices, the manual confirmations, live peer traffic and 60 seconds of operation after scanning. Heap integrity and a 4 KiB RAM sample are checked every five seconds. Watch for unexpected resets. This is a smoke test, not full GPIO or memory coverage.

Record board markings, LED sequence and serial report. A failed check may indicate an incompatible board profile. No physical test results have been recorded yet.
