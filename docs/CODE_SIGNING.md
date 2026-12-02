# Code Signing and SmartScreen Status

Date: 2026-12-03

## Current state

The release artifacts are **not Authenticode signed**:

| File | Signature status |
|---|---|
| `NEXUS-1.0.0-rc.8-Setup.exe` | NotSigned |
| `NEXUSHub.exe` | NotSigned |
| `nexus.exe` | NotSigned |
| `nexus-server.exe` | NotSigned |

`Get-AuthenticodeSignature` reports no signer certificate for each file.

Windows Defender was enabled (real-time protection on, signatures updated
2026-12-03). A Defender custom scan of `release/rc8` completed without a
reported threat. SmartScreen reputation and browser/download warnings were not
measured; those require a signed, timestamped artifact distributed over time
and are tracked as a manual item.

## What is required

Code signing needs a certificate and private key that this environment does not
contain. No certificate was purchased, generated as a trusted identity, or
exported.

Minimum release process with a certificate:

```powershell
signtool sign /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 `
  /f path\to\certificate.pfx /p <password> `
  NEXUS-1.0.0-rc.8-Setup.exe NEXUSHub.exe nexus.exe nexus-server.exe
```

Do not commit the PFX or password. Use a hardware token/HSM or the CA's signing
service where available, timestamp both the executables and installer, and
verify with:

```powershell
Get-AuthenticodeSignature .\NEXUS-1.0.0-rc.8-Setup.exe
```

## Release decision

Unsigned RC builds are suitable for local/manual verification only. Official
public distribution should use a valid code-signing identity and a fresh
Defender/SmartScreen check on the final signed binaries. This remains
`MVQ-05` in `docs/MANUAL_VERIFICATION_QUEUE.md`.
