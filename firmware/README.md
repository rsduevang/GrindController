# Automatic secure OTA development firmware

This is the motor-disconnected development base for the ESP32-S3 coffee controller and ESP32-C3 water scale. It uses ESP-IDF with two application slots, signed OTA app verification, HTTPS certificate validation and bootloader rollback. The diagnostic firmware remains available in [`diagnostics`](../diagnostics/).

## Security and owner control

- The boards make outbound HTTPS requests. They expose no network update server or upload endpoint. The provisioned URL must serve a direct HTTP 200 response with a Content-Length; redirects, HTTP and incomplete or oversized downloads are rejected.
- ESP-IDF verifies RSA-3072 Secure Boot v2 application signatures on OTA activation using the public key in the running signed application. A signing key generated for this installation must stay private and outside the repository. An attacker controlling the TLS server still needs that key to install their own code.
- Firmware checks the target chip, project name, app security version and numeric release version. A version at or below the running release is rejected. A local version floor is saved after successful rollback validation. A failed trial boot can still roll back to the last known working app.
- Provision the per-installation ESP-NOW encryption keys and trusted release source during initial installation. The existing settings layout and pair keys survive migration. Protocol 2 uses encrypted unicast plus authenticated frames, boot-session checks and sequence checks to exchange connection state and transfer Wi-Fi settings between the paired boards.
- **Allow Firmware Update** is independent of Wi-Fi connectivity. It defaults to Yes for the display-free development phase as requested. Once the v0.2 menu is delivered, issue [#17](https://github.com/rsduevang/GrindController/issues/17) adds the owner-operated Yes/No setting and authenticated staged updates of the C3, without access to BOOT.
- When permission is Yes, the S3 polls the trusted HTTPS manifest automatically. The C3 installs the announced compatible release first. The S3 waits for its peer to reconnect, pass its trial boot and advertise the release before installing its own image. Routine checks, installation, restart and validation require no BOOT, RST, USB update request or power cycle. Transient errors use bounded backoff, and a release that fails its trial boot is persistently blocked.
- The S3 provides an authenticated HTTPS browser page for network status, Wi-Fi setup, opening the protected hotspot and changing update permission. The hotspot, Wi-Fi setup page and normal browser interface have independent randomly generated real-word passwords. Setup-page and normal browser credentials each contain four EFF words plus two random digits; the temporary hotspot uses one random word plus two digits as requested. Both persist through updates. The OLED alternates connection details (Wi-Fi name and IP for each board) with the appropriate browser address, username `owner`, and password. Password display/reset in the encoder menu is tracked in #18 for v0.4.
- If Wi-Fi has never been configured or cannot reconnect for 90 seconds, the S3 opens its WPA2 setup hotspot `GrindControllerS3`. Join with its hotspot password and open `https://192.168.4.1/`. Trust the unique device certificate using its public fingerprint through a trusted local connection. The setup page uses the setup password; the normal LAN interface uses the independent browser password. The owner can reopen the hotspot from the authenticated browser. It closes after successful setup.
- A browser Wi-Fi change is tested before it replaces saved settings. The S3 transfers the candidate network and selected access point to its paired C3. It saves the S3 configuration only after the C3 reports a verified connection on the same access point. Failed setup restores the S3's previous network. An unconfigured paired C3 searches 2.4 GHz channels for its S3. The protected setup supports a pair whose trust keys and OTA source were installed initially; first-time cryptographic pairing remains part of trusted installation.

This development mode verifies signatures during OTA and leaves hardware secure boot, flash encryption, encrypted NVS and hardware anti-rollback eFuses disabled for USB recovery. It protects the network update path; physical flash access can circumvent software enforcement and expose locally stored credentials. Evaluate production provisioning, key rotation/revocation, encrypted storage and recovery on separate test hardware before permanently setting eFuses. To rotate the current development signing key, provision a new signed USB image on both boards. Back up the signing key securely; losing it requires USB re-provisioning.

The S3 firmware drives the future active-high grind-request pin GPIO14 low. Keep the grinder and relay disconnected. The hardware interlock and production grinder approval remain prerequisites to powered integration.

## Build and sign

While the setup hotspot is open, the S3 OLED alternates an enlarged, inverted
QR code (20 seconds), hotspot details (10 seconds), and setup sign-in details
(10 seconds). Join `GrindControllerS3` manually with the simple hotspot password.
Then scan the QR to open the setup page: it contains the HTTPS URL, username
`owner`, and the independent setup-page password in a URL fragment. The static
sign-in shell removes the fragment and uses the credential in memory to call
authenticated APIs. Credentials are not sent in query strings or server paths.
The page can also be opened manually at `https://192.168.4.1/` using the OLED's
`User:` and `Pass:` details. An untrusted device certificate still requires the
owner's first-use trust decision. The QR does not contain home Wi-Fi credentials
or the normal LAN credential. It disappears when the hotspot closes.

Generated passwords use real words from the EFF Long Wordlist, with independent
random selections and two random digits. The hotspot uses one word of at least
six letters plus the digits, meeting WPA2's eight-character minimum. This simple
hotspot credential is easier to guess and is not the protection for settings:
the separate setup-page credential, HTTPS and login rate limits remain required.
The authenticated owner can open the hotspot for ten minutes; initial/recovery
setup stays available until the pair reconnects successfully. On first boot of
0.0.6 the device creates and persists new real-word credentials, while preserving
its TLS identity, home-network settings and pair keys. Existing synthetic-word
credentials are no longer accepted by 0.0.6. Passwords are wrapped at word
boundaries on the OLED with exact case. The encoder menu work remains later.

Use Python 3.11 and an isolated environment if delivering from a clean checkout.

```sh
python -m pip install platformio==6.1.18 esptool==4.8.1 pyserial
cd firmware
pio run
python -m espsecure generate_signing_key --version 2 /secure/local/grind-signing-key.pem
python tools/sign_release.py --key /secure/local/grind-signing-key.pem --version 0.0.3 --output artifacts/0.0.3
```

Generate a signing key once on the owner's trusted PC; keep it in a restricted local directory and retain a protected offline backup. Re-use it for subsequent versions. Never copy it into a Git checkout or CI secrets just to build a prototype. CI builds both boards and checks image signing and size with disposable keys whose images must not be used on provisioned boards.

The release script verifies the target and version, signs each application, verifies the signature, checks the slot size and creates a manifest with the version, size, SHA-256 and public key fingerprint. The C3 has two 1.875 MiB slots, while the S3 has two 7 MiB slots. The `*-usb.bin` files contain bootloader, partition table, an erased OTA selection partition and the signed app at offset `0x20000`. The `s3.bin` and `c3.bin` files are application-only OTA images.

Set `GRIND_VERSION` before building to produce a later three-part numeric version. Reconfigure the build when the version changes. Use a strictly increasing version for subsequent releases. The automatic updater requires a manifest with `protocol` equal to 2, a common numeric `version`, and a SHA-256 digest and matching version for each board under `images.s3` and `images.c3`. `sign_release.py` generates this manifest. Publish both signed images and then atomically replace the manifest. The source must remain reachable for future automatic updates.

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

Build and sign a higher release and publish its images and manifest to the configured HTTPS server. Leave both boards powered. They coordinate C3-first installation automatically while the S3 keeps its motor request off. The new image must pass memory, Wi-Fi and authenticated peer-link checks before ESP-IDF marks it valid. If a trial fails, bootloader rollback retains the previous image and configuration. The `status` USB command is read-only. The optional physical recovery commands from the previous firmware remain available, but automatic OTA does not use them.

For a reproducible automatic update test, install signed 0.0.3, serve signed 0.0.4, and run `python tools/observe_automatic.py --version 0.0.4 --output artifacts/automatic-test.json`. The observer sends only USB status queries and records automatic install events, trial validation, final connection state and C3-before-S3 ordering. It never presses buttons or sends an update command. On a trusted local USB connection, `owner` retrieves browser credentials and the public device certificate for local certificate-pinned API tests; store that result outside Git and avoid displaying it in shared logs.

To set OTA permission before the menu is available, open the physical provisioning window and send `{"action":"allow","value":false}` or `{"action":"allow","value":true}` followed by a newline over the appropriate USB port. The persistent setting affects OTA only. During download, revoking permission aborts the inactive-slot write before activation; after activation a valid signed image completes the rollback-protected boot. Keep both boards at the same permission in the development phase.

## Bench verification

- Build both targets, verify their signing configuration and confirm the signed application fits each slot.
- Bootstrap a lower-numbered signed build over USB, provision Wi-Fi and the pair keys, then deliver a newer release over HTTPS to each board in sequence. Check `OTA_SELF_TEST_PASS`, the new version/slot and reconnecting encrypted peer heartbeat.
- Serve the running release again; reject it. Reject a wrong-board image, corrupted or differently signed newer image, missing file, bad certificate and unauthorized update. Disconnect power or the network during transfer and during trial boot to verify the previous app and configuration survive.
- Verify the grinder is physically disconnected throughout. Check for low GPIO14 (S3) and never test a motor with the OTA bench firmware.

References: [ESP-IDF OTA and rollback](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32/api-reference/system/ota.html), [signed OTA verification](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32/security/secure-boot-v2.html), [ESP32-C3 security](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32c3/security/security.html).
