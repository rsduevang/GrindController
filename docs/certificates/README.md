# Owner installation trust profile

This profile contains only the public CA certificate for the owner's current
GrindController installation. It contains no private keys, passwords, Wi-Fi
settings or device-management enrollment. It is not a universal project CA.

On an iPhone, open the profile's GitHub download in Safari, then install it from
Settings > Profile Downloaded. After installation, open Settings > General >
About > Certificate Trust Settings and enable full trust for GrindController
Local CA. Reopen https://gc-s3.local/ or scan the normal Login QR again.

The public CA SHA-256 must match the controller's Settings > Web access >
Certificate trust screen:

```
5705037a8c35f39f22330067955675ffd2ac0224988a05d57d5783d00cbf626c
```

Trust this profile only for this installation. Other owners generate and use
their own CA with the provisioning tool. The CA signing key stays on the PC,
outside the repository and the controller.

[Apple: install a profile](https://support.apple.com/en-us/102400)
[Apple: enable certificate trust](https://support.apple.com/en-us/102390)
