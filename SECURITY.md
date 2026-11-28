# Security

Winix Explorer 0.1.0 Beta is experimental. No stable-release security support period has been established. The packaging baselines are Debian 13, Ubuntu 25.04 and Fedora 41, with the bounded verification described in the [README](README.md). Keep distribution-managed libraries and services updated.

Preview parses untrusted files in an isolated worker; This PC can perform privileged storage operations through native authorization. Read the [Preview security model](winixpreview/SECURITY.md). Combined packages include private FFmpeg and Bubblewrap copies: Winix must maintain those copies; distribution updates maintain the other system components.

## Reporting a vulnerability

Use the repository's **Security → Report a vulnerability** channel when private reporting is enabled. If it is unavailable, contact **JokanderX at [abrt2551@gmail.com](mailto:abrt2551@gmail.com)** with a brief description and affected version. Agree on a private exchange before sending sensitive fixtures. Do not post exploit details, credentials or personal documents in public issues.

Provide the source revision or exact package hash, component, distribution, dependency versions, reproduction steps and a minimal non-sensitive fixture. Maintainers must review that private reporting is available on the actual repository before advertising it as enabled.

## Verification scope

CI checks source, builds and the selected automated tests. It cannot establish every native desktop, network, privileged storage or sandbox behavior. Record the exact target, artifact, test results, skips and unverified cases using the [test guide](docs/testing.md). Passing historical tests does not certify a newly rebuilt Beta package.
