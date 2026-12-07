# Code Signing and SmartScreen Status

Date: 2026-12-03

## Current state

The release artifacts are **not Authenticode signed**:

| File | Signature status |
|---|---|
| `NEXUS-1.0.0-rc.9-Setup.exe` | NotSigned |
| `nexus.exe` | NotSigned |
| `nexus-server.exe` | NotSigned |

The legacy `NEXUSHub.exe` is no longer shipped and is not part of the signing
set.

`Get-AuthenticodeSignature` reports no signer certificate for each file.

Windows Defender was enabled (real-time protection on, signatures updated
2026-12-03). A Defender custom scan of `release/rc9` completed without a
reported threat. SmartScreen reputation and browser/download warnings were not
measured; those require a signed, timestamped artifact distributed over time
and are tracked as a manual item.

## What is required

Code signing needs a certificate and private key that this environment does not
contain. No certificate was purchased, generated as a trusted identity, or
exported.

Typical requirements and cost ranges (verify with each CA; prices vary):

- Organization validation (OV) code-signing certificate: approximately
  USD 200–450/year.
- Extended validation (EV) code-signing certificate: approximately
  USD 300–700/year.
- Business/identity verification documents and a hardware token or cloud HSM
  are commonly required by current CA/Browser Forum rules.
- Timestamping service, secure key custody, renewal, and revocation procedures.
- SmartScreen reputation is not guaranteed by signing alone; it is earned over
  time by signed, timestamped distribution. EV certificates may receive faster
  initial reputation but this is not a guarantee.
- Sign all shipped executables and the installer, then verify the chain and
  timestamp before publishing.

These are planning estimates only. No purchase or contract is authorized by
this document.

Minimum release process with a certificate:

```powershell
signtool sign /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 `
  /f path\to\certificate.pfx /p <password> `
  NEXUS-1.0.0-rc.9-Setup.exe nexus.exe nexus-server.exe
```

Do not commit the PFX or password. Use a hardware token/HSM or the CA's signing
service where available, timestamp both the executables and installer, and
verify with:

```powershell
Get-AuthenticodeSignature .\NEXUS-1.0.0-rc.9-Setup.exe
```

## Release decision

Unsigned RC builds are suitable for local/manual verification only. Official
public distribution should use a valid code-signing identity and a fresh
Defender/SmartScreen check on the final signed binaries. This remains
`MVQ-05` in `docs/MANUAL_VERIFICATION_QUEUE.md`.
