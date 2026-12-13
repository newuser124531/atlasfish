# Contributing

Changes should be focused, reproducible and accompanied by enough information to
review their effect on the application.

## Report an issue

Include the application version, Sailfish OS version, device, steps to reproduce,
expected behaviour and actual result. For routing problems, identify the mode,
provider and whether the relevant maps or offline data were installed. Use a
synthetic example or redact private locations and account details.

Follow the [screenshot checklist](docs/sharing-screenshots.md) before attaching
images. Use public landmarks for reproducible route examples, and remove
location-relative distances as well as saved labels and coordinates.

Report security-sensitive problems through the process in [Security](SECURITY.md).

## Prepare a change

- Work against the pinned source and preserve the managed-source checks.
- Keep changes separate from generated resources, downloaded maps and personal data.
- Update the relevant guide and changelog when behaviour changes.
- Run checks appropriate to the change and record device test results.

The [build guide](BUILDING.md), [architecture](docs/architecture.md) and
[UI guidelines](docs/ui-guidelines.md) describe the project conventions.

Translation changes must preserve placeholders and keep the language selector,
catalogues and voice codes consistent. Voice catalogue changes also need exact
asset metadata, model paths, checksums and notices. See [localisation](docs/localisation.md)
and [voices](docs/voices.md).

## Release changes

Use a new application version for a corrected release. Keep existing release
assets available and record the tested package checksum. Dependency updates need
source provenance and actual build evidence, as described in
[dependency maintenance](docs/dependencies.md).

## Maintainer commit identity

Configure the project checkout before committing release changes:

```bash
git config user.name newuser124531
git config user.email 362872423+newuser124531@users.noreply.github.com
git config user.useConfigOnly true
```

Release publication also sets the project name and noreply address explicitly.
