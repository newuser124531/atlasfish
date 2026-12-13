# AtlasFish

<img src="docs/branding/atlasfish-wordmark.svg" alt="AtlasFish" width="320">

Offline maps, navigation and public transport for Sailfish OS.

AtlasFish brings map browsing, route planning and journey guidance together in a
native interface built for ARM64 Sailfish devices.

## Features

- Offline maps, address search and driving, walking and cycling routes.
- Public transport planning through Transitous and optional HERE integration.
- Regional offline transport data and saved journeys.
- Editable route endpoints, one-tap origin/destination swapping, stops and calculated alternatives.
- Local voice guidance, downloadable voices and independent language settings.
- Bookmarks, tracks, saved-label search and native sharing.

Transport coverage, live information and offline features depend on the selected
provider and downloaded data. [Known issues](KNOWN_ISSUES.md) describes the current
limitations.

## Getting started

Install an ARM64 package from the [release channel](https://github.com/newuser124531/atlasfish/releases),
then download the maps you need and choose your navigation preferences.
Version 0.5.4 is validated on Jolla Phone (2026), Sailfish OS 5.2.0.22; see the
[validation record](docs/production-validation.md) for scope.
See [installation](INSTALL.md) for updates and [migration](docs/migration.md) for
moving from the earlier application.

| Guide | Covers |
|---|---|
| [Route planning](docs/routing.md) | Directions, endpoint editing, route modes and guidance |
| [Search and saved places](docs/search.md) | Saved labels, result priority and search filters |
| [Voice guidance](docs/voices.md) | Voice selection, downloads and offline playback |
| [Languages](docs/localisation.md) | Interface, map and voice language settings |
| [Privacy](PRIVACY.md) | Local data, accounts and online services |

## Development

The repository contains the AtlasFish application sources, managed core
overrides, documentation and build tools. Source preparation uses an exact native
CoMaps revision and pinned dependencies. See [building](BUILDING.md) for the SDK
workflow and [third-party notices](THIRD_PARTY_NOTICES.md) for upstream attribution.

[Building](BUILDING.md) · [Testing](TESTING.md) · [Architecture](docs/architecture.md) ·
[Contributing](CONTRIBUTING.md) · [Changelog](CHANGELOG.md) · [Security](SECURITY.md)

## Credits

AtlasFish builds on [CoMaps](https://codeberg.org/comaps/comaps) and its
[native Sailfish port](https://tangled.org/snatch.dk/comaps-sailfish), with map data
from OpenStreetMap contributors and services from the providers named in the app.
It is an independent project. Third-party notices are included in the application.
