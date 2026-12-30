# 0009. A Signing Certificate Made on the Computer

- Status: Accepted
- Date: 2026-12-30

## Context

macOS ties the Screen Recording permission to the signature of an app. Without a certificate the signature is only a checksum of the build, so every update was a new app to macOS and asked for the permission again.

## Decision

`just install-app` signs with a certificate that `just certificate` creates once, on the computer that builds the app. macOS then knows the app by its identifier and this certificate, which stay the same between builds.

The certificate does not have to be trusted, because macOS only compares it. Its key stays in the login keychain, cannot be exported, and is never in the repository. An Apple certificate was ruled out for now, because it costs money each year and is only needed to give the app to other people.

## Consequences

- The permission has to be given once more after the first build with the certificate.
- Deleting the certificate, or building on another computer, starts over with a new one.
- The certificate ends after ten years.
- Other people's computers still warn about the app.
