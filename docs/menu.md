# OLED menu design

Status: design for #30; implementation is split across #31, #32 and #33 in
v0.2. The connected bench has an S3, C3 and the S3 OLED/encoder, with no scales
or grinder connected. ProFont is the selected font.

## Navigation

- Normal power-on opens Brew. The current page stays visible until an input or
  a necessary update/fault transition; there is no timed page carousel.
- Turn the encoder to move or edit. Press to open/confirm. Hold its push button
  for two seconds to open Settings from Brew, or go back/cancel elsewhere.
- A hold consumes its release. Saving or opening a page cannot carry that
  press into another action. A held button at startup must be released first.
- Settings → Web access → Sign out browsers revokes all remembered browser
  sessions after a Yes/No confirmation, default No. Hold cancels the action.
- Confirmed values are saved; turning alone is a preview. Failed saves leave
  the confirmed value intact and show an error.
- Updates temporarily own the screen through peer restart, retries and S3
  validation. Normal startup after the update returns to Brew.
- Active dosing will use a separate stop path; settings/navigation cannot
  authorize a motor start. Bench firmware keeps the request output low.

## Screen map

```text
Brew                                      ← normal startup
  Water first
  Beans first
  Recipe / base ratio
  Strength: lighter / normal / stronger
  [hold 2 s]
Settings
  Recipe
    Base ratio
    Lighter percentage
    Stronger percentage
  Firmware
    Allow Firmware Update: Yes / No
    Versions and update status
  Wi-Fi
    GC-S3 connection details
    GC-C3 connection details
    Open protected setup hotspot
    Hotspot name / Pass
    Setup-page QR
    Setup-page User / Pass
    Reset paired Wi-Fi [confirm, default No]
  Web access
    Normal settings login QR
    Normal page User / Pass
    Local certificate / trust information
  Display
    Font: ProFont / Helvetica / 6x10
  Language
    Dansk / English
  Device
    Versions and peer state
```

List screens have a title/position, three visible choices and a fixed Back
hint. The highlight scrolls through longer lists; the display does not advance
by itself. Detail screens wrap text at word boundaries instead of scrolling
passwords. Long network names use their own detail page.

```text
Brew                 1/4
> Water first
  Beans first
  Recipe 60.0 g/L
Hold 2s: Settings
```

```text
Settings             1/7
> Recipe
  Firmware
  Wi-Fi
Hold: Back
```

## Brewing and recipes

The saved base recipe defaults to 60 g/L. Water-first confirms the measured
water target before taring the coffee vessel; beans-first saves the water
target from the measured beans. Changing containers preserves a confirmed
target. Changing ratio or strength invalidates a previously confirmed target.

Lighter and stronger are one-brew choices, with independently saved percentage
settings (initially 10% each). A completed or cancelled brew returns strength
to Normal. The saved base recipe remains unchanged. Ratio and unit arithmetic
is #3; live weighing, tare and target confirmation is #6; strength is #21.

With no scales, flow screens show unavailable readings and explicitly state
that the scale is disconnected. They do not invent weights or start dosing.
Calibration (#4) and automatic/timed dosing (#7–#9) are added only when their
underlying features are ready.

## Connectivity and access

The normal settings QR opens the normal local HTTPS page with its own
credential. Setup uses a different QR and credential on the protected hotspot.
Both carry URL/User/Pass in a fragment cleared by the page. The simple hotspot
password remains separate from those two stronger real-word credentials.

The intended normal URL is `https://gc-s3.local/`, with the current LAN IP as a
fallback. A local CA signs a certificate for that hostname and the private IPs;
its signing key stays on the PC. Each client must trust that CA once. A local
hostname or self-signed certificate cannot silently establish client trust.
No registered domain or public DNS change is required (#33).

Wi-Fi, web access and all settings remain independent of Allow Firmware
Update. The Firmware menu changes the persistent permission on both paired
boards; ordinary eligible updates remain fully automatic.

## Later additions

Named recipe creation/editing and the browser recipe store are #18. Browser
password display/reset stays under Web access and must invalidate old access
without changing setup or home Wi-Fi credentials. Usage (#20) adds Today,
This week, This year and All time to both menu and browser. Those pages appear
when real event storage is available, rather than showing fabricated zeroes.

Shared Dansk/English labels and decimal formatting are #14. Future menu work
uses the same preference store and message keys as the browser.
