# Security

## Report a vulnerability

Contact the repository maintainer privately. Use GitHub private vulnerability
reporting when it is available; otherwise use the project's established private
contact channel. Include the affected version, device and OS, feature, impact and
a minimal reproduction.

Redact credentials, OAuth callbacks, private locations, and personal account data.
Use synthetic inputs instead of live tokens or complete device backups.

## Application controls

Newuser Atlas uses Sailfish Secrets for account tokens and service keys, OAuth PKCE
for OpenStreetMap sign-in, and HTTPS with certificate verification for downloads
and service requests. Optional voice downloads require trusted publisher
checksums and bounded extraction before preparation.

The application uses restrictive defaults for private files, bounded incoming
links and redacted application diagnostics. The build checks managed source,
package paths, file permissions, and the final RPM payload. Release publication
binds the evidence to the package checksum.

## Review scope

These controls need device and dependency review as the application evolves.
Outstanding work includes the Secrets lifecycle, inherited TLS and redirect
paths, runtime isolation, malformed map/model input, installed-model integrity,
crash handling and package signing.

An RPM checksum verifies that a transfer matches the published file. Publisher
identity also depends on the release channel and any package signing in use.
Keep those concerns separate in release validation.

See [dependency maintenance](docs/dependencies.md), [release evidence](docs/audit-workflow.md)
and the [release checklist](docs/release-readiness.md).
