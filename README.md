# AtlasFish

<img src="docs/branding/atlasfish-wordmark.svg" alt="AtlasFish" width="300">

Offline maps, voice navigation and public transport for ARM64 Sailfish OS devices.

[Releases](https://github.com/newuser124531/atlasfish/releases) · [Installation](INSTALL.md) · [User guide](docs/user-guide.md) · [Privacy](PRIVACY.md) · [Known issues](KNOWN_ISSUES.md)

## Getting started

Install the ARM64 RPM and download a region in **Settings → Offline maps**.
Search for a place, tap **Route to** and choose how to travel. Check the
alternatives before starting guidance.

- **Explore** downloaded maps, addresses and saved places. Switch between **List** and **Map** with the same opening hours and rating filters.
- **Navigate** by car, on foot or by bike with offline routing and downloadable voices.
- **Plan public transport** with Transitous, optional HERE integration, regional offline data and saved journeys. Coverage varies by region.
- **Read and write reviews** with [Mangrove](docs/mangrove.md). Automatic mode looks up the selected place online. Choose **Settings → Reviews → Offline only** to keep review lookups local.
- **Save and share** places, tracks and journeys. Sign in to OpenStreetMap to edit map data.

The [screenshot gallery](docs/screenshots/README.md) shows an earlier interface.
Updated screenshots for 0.6.0 are pending.

## Guides

[Search and saved places](docs/search.md) · [Route planning](docs/routing.md) ·
[Voices](docs/voices.md) · [Languages](docs/localisation.md) · [Migration](docs/migration.md)

## Development

AtlasFish combines a native Silica interface with a pinned CoMaps core.
The [build guide](BUILDING.md) covers source preparation, the Sailfish SDK
and ARM64 packaging. See the [changelog](CHANGELOG.md) for release history
and the [validation record](docs/production-validation.md) for the tested 0.5.4 configuration.

[Architecture](docs/architecture.md) · [Testing](TESTING.md) · [Contributing](CONTRIBUTING.md) · [Security](SECURITY.md)

## Credits and licences

AtlasFish is an independent project based on [CoMaps](https://codeberg.org/comaps/comaps)
and its [native Sailfish port](https://tangled.org/snatch.dk/comaps-sailfish).
Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright).
AtlasFish code is licensed under [Apache 2.0](LICENSE). See [NOTICE](NOTICE),
[third-party licences](THIRD_PARTY_NOTICES.md) and [source provenance](docs/provenance.md)
for component terms and attribution.

The developer uses AI as a tool for coding, testing and documentation.
