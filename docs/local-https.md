# Local HTTPS and login QR

The normal address is `https://gc-s3.local/`. The S3 advertises that name using
mDNS. Its current private LAN IP is also included in the server certificate;
the setup page uses `https://192.168.4.1/`.

A local CA is created on the owner's PC. Its signing key stays under
`%LOCALAPPDATA%\GrindController\browser-ca`, outside the repository and device.
Only the server certificate and public CA certificate are installed on the S3;
the S3 retains its existing server key. The CA is constrained to `gc-s3.local`
and the private `192.168.0.0/16` range. No public domain or DNS change is needed.

## First installation

After the menu firmware is installed and the controller is idle, run:

```powershell
python firmware/tools/provision_web_certificate.py --ip DEVICE_IP
```

The helper uses the existing private owner store and verifies the old HTTPS
identity before sending the replacement. The device checks that the new leaf
matches its key, saves the certificate record atomically and restarts. The
helper then validates the exact new leaf against the local CA. Credentials and
the signed-OTA authority are independent of this browser certificate.

The public trust files are generated under `firmware/artifacts/`:

- `GrindController-Local-CA.cer` for Windows and Android.
- `GrindController-Local-HTTPS.mobileconfig` for iPhone/iPad. It contains only
  the public root certificate, with no management enrollment.

Transfer these public files from the trusted PC to each phone, for example
through the owner's OneDrive. Compare the CA SHA-256 printed by the helper with
Settings → Web access → Certificate trust on the OLED when checking identity.
Keep the CA signing key private; it is not one of the files to transfer.

## Client trust

Windows uses the CA in the current user's Trusted Root store. Validate both
the hostname and IP with a normal browser or `Invoke-WebRequest`, without a
certificate-validation bypass.

On iPhone/iPad, install the certificate profile, then open Settings → General
→ About → Certificate Trust Settings and enable full trust for GrindController
Local CA. [Apple's instructions](https://support.apple.com/en-us/102390).

On Android, open certificate installation in the security/credential settings,
choose CA certificate and select the `.cer` file. Menu labels vary between
manufacturers and versions. [Google's certificate settings guide](https://support.google.com/pixelphone/answer/2844832?hl=en).

A self-signed/local CA cannot silently grant itself trust on a phone. Complete
this once per client, then open Settings → Web access → Login QR on the OLED.
The normal QR carries the normal page's User/Pass in a URL fragment which the
page removes before API calls. The setup page has its own QR and credential.

## Renewal and changed addresses

Leaves last one year. Re-run the helper before expiry, using the same CA files;
the phone/PC trust anchor stays unchanged. `--prepare-only` exports the public
trust files and prepares a leaf without installing it. A saved matching CA/key
pair is required; the helper will not silently replace an incomplete CA.

Prefer the `.local` hostname after a DHCP address change. Reissue the leaf with
`--ip NEW_IP` to update direct-IP access within the configured private range.
Changing or losing the CA requires deliberate re-enrollment on clients. Keep
a protected backup of the CA key/certificate and the separate OTA signing key.
