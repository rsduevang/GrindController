# Secure OTA development firmware

This is the motor-disconnected development base for the ESP32-S3 coffee controller and ESP32-C3 water scale. It uses ESP-IDF with two application slots, signed OTA app verification, HTTPS certificate validation and bootloader rollback. The diagnostic firmware remains available in [`diagnostics`](../diagnostics/).

## Security and owner control

- The boards make outbound HTTPS requests. They expose no network update server or upload endpoint. The provisioned URL must serve a direct HTTP 200 response with a Content-Length; redirects, HTTP and incomplete or oversized downloads are rejected.
- ESP-IDF verifies RSA-3072 Secure Boot v2 application signatures on OTA activation using the public key in the running signed application. A signing key generated for this installation must stay private and outside the repository. An attacker controlling the TLS server still needs that key to install their own code.
- Firmware checks the target chip, project name, app security version and numeric release version. A version at or below the running release is rejected. A local version floor is saved after successful rollback validation. A failed trial boot can still roll back to the last known working app.
- Network settings and the per-installation ESP-NOW encryption keys are provisioned over USB in a physical authorization window. The device never prints them. The paired heartbeat carries only the link's health and protocol version, and uses encrypted unicast on the station's Wi-Fi channel. No radio commands control the motor or authorize OTA.
- **Allow Firmware Update** is independent of Wi-Fi connectivity. It defaults to Yes for the display-free development phase as requested. Once the v0.2 menu is delivered, issue [#17](https://github.com/rsduevang/GrindController/issues/17) adds the owner-operated Yes/No setting and authenticated staged updates of the C3, without access to BOOT.
- For now hold BOOT for 2–5 seconds, then release to start a configured update. Hold BOOT for at least 6 seconds and release to open a three-minute USB provisioning window. Reconfigure a network or change permission only during that window. RESET must be released throughout.

This development mode verifies signatures during OTA and leaves hardware secure boot, flash encryption, encrypted NVS and hardware anti-rollback eFuses disabled for USB recovery. It protects the network update path; physical flash access can circumvent software enforcement and expose locally stored credentials. Evaluate production provisioning, key rotation/revocation, encrypted storage and recovery on separate test hardware before permanently setting eFuses. To rotate the current development signing key, provision a new signed USB image on both boards. Back up the signing key securely; losing it requires USB re-provisioning.

The S3 firmware drives the future active-high grind-request pin GPIO14 low. Keep the grinder and relay disconnected. The hardware interlock and production grinder approval remain prerequisites to powered integration.

## Build and sign

Use Python 3.11 and an isolated environment if delivering from a clean checkout.

```sh
python -m pip install platformio==6.1.18 esptool==4.8.1 pyserial
cd firmware
pio run
python -m espsecure generate_signing_key --version 2 /secure/local/grind-signing-key.pem
python tools/sign_release.py --key /secure/local/grind-signing-key.pem --version 0.0.2 --output artifacts/0.0.2
```

Generate a signing key once on the owner's trusted PC; keep it in a restricted local directory and retain a protected offline backup. Re-use it for subsequent versions. Never copy it into a Git checkout or CI secrets just to build a prototype. CI builds both boards and checks image signing and size with disposable keys whose images must not be used on provisioned boards.

The release script verifies the target and version, signs each application, verifies the signature, checks the slot size and creates a manifest with the version, size, SHA-256 and public key fingerprint. The C3 has two 1.875 MiB slots, while the S3 has two 7 MiB slots. The `*-usb.bin` files contain bootloader, partition table, an erased OTA selection partition and the signed app at offset `0x20000`. The `s3.bin` and `c3.bin` files are application-only OTA images.

Set `GRIND_VERSION` before building to produce a later three-part numeric version. Reconfigure the build when the version changes. Use a strictly increasing version for subsequent releases.

## First installation over USB

Back up existing firmware and configuration. Identify each board's USB port and chip. Use the signed combined image for that board, at offset zero. The initial OTA layout replaces the diagnostic partition table, so keep the motor disconnected and migrate existing data explicitly before using this procedure on a production device.

```sh
python -m esptool --chip esp32s3 --port S3_PORT write_flash 0x0 artifacts/0.0.2/s3-usb.bin
python -m esptool --chip esp32c3 --port C3_PORT write_flash 0x0 artifacts/0.0.2/c3-usb.bin
```

Reset after flashing with BOOT released. At 115200 baud the serial console reports the role, release, running slot, Wi-Fi and paired-peer status, OTA permission and self-test status. It never echoes configuration commands. A standalone USB app starts in `ota_0`.

## Provision and update

Use an owner-controlled HTTPS server hosting the board-specific signed applications and manifest. For a local bench server, the provided helper generates a private CA and an IP-address TLS certificate in a protected local directory. Provision its public CA over USB. For public HTTPS, omit `--ca` to use the normal ESP-IDF root bundle. The server requires a stable LAN address and network reachability from the boards. Both boards should connect to the same 2.4 GHz access point/channel for paired link tests.

```sh
python tools/serve.py --address 192.168.1.10 --identity /secure/local/grind-tls --release artifacts/0.0.2
python tools/provision.py --s3 S3_PORT --c3 C3_PORT --base-url https://192.168.1.10:8443 --ca /secure/local/grind-tls/ca.pem
```

Provisioning prompts locally for SSID and a hidden Wi-Fi password, creates random pair keys and requires a separate physical authorization window on each board. No credentials are committed or printed. It also sets the device clock for TLS; SNTP supplies time when the device has lost its clock. Use WPA2 or stronger. `--disable-ota` initially sets permission to No.

The DHCP hostnames are `GrindControllerS3` and `GrindControllerC3`. The USB status reports the actual access-point BSSID and channel. If a mesh network has multiple 2.4 GHz access points, choose a common BSSID reachable by both boards so the encrypted ESP-NOW link remains on the same channel after restart. During each board's physical USB provisioning window, send `{"action":"access_point","bssid":"001122334455","channel":6}` with the actual BSSID and channel, without the colons. This stores only the preferred access point separately from the Wi-Fi and pair keys and restarts the board. Send `{"action":"access_point","automatic":true}` in that window to restore automatic access-point selection. Full Wi-Fi reprovisioning also restores automatic selection. Keep the two boards on the same reachable 2.4 GHz channel.

Build and sign a higher release and serve its `s3.bin` and `c3.bin`. Update one board at a time with the BOOT hold described above. The running image continues operating while the inactive slot is downloaded. Activation verifies the complete signed image. The new image must pass local memory, Wi-Fi and (if paired) authenticated peer-link checks before ESP-IDF marks it valid. Check that the peer reconnects before updating the second board. If a trial fails, bootloader rollback retains the previous image and configuration. The `status` USB command is always read-only.

To set OTA permission before the menu is available, open the physical provisioning window and send `{"action":"allow","value":false}` or `{"action":"allow","value":true}` followed by a newline over the appropriate USB port. The persistent setting affects OTA only. During download, revoking permission aborts the inactive-slot write before activation; after activation a valid signed image completes the rollback-protected boot. Keep both boards at the same permission in the development phase.

## Bench verification

- Build both targets, verify their signing configuration and confirm the signed application fits each slot.
- Bootstrap a lower-numbered signed build over USB, provision Wi-Fi and the pair keys, then deliver a newer release over HTTPS to each board in sequence. Check `OTA_SELF_TEST_PASS`, the new version/slot and reconnecting encrypted peer heartbeat.
- Serve the running release again; reject it. Reject a wrong-board image, corrupted or differently signed newer image, missing file, bad certificate and unauthorized update. Disconnect power or the network during transfer and during trial boot to verify the previous app and configuration survive.
- Verify the grinder is physically disconnected throughout. Check for low GPIO14 (S3) and never test a motor with the OTA bench firmware.

References: [ESP-IDF OTA and rollback](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32/api-reference/system/ota.html), [signed OTA verification](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32/security/secure-boot-v2.html), [ESP32-C3 security](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32c3/security/security.html).
