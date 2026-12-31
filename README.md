# Newuser Atlas

Newuser Atlas (formerly AtlasFish) provides offline maps, voice navigation, and
public transport directions for ARM64 Sailfish OS devices. The launcher shows
**Atlas** and the RPM package name is `harbour-atlasfish`.

<p>
  <img src="docs/screenshots/map.webp" alt="Street map with a search bar and category shortcuts" width="210">
  <img src="docs/screenshots/driving-guidance.webp" alt="Driving guidance with turn and lane instructions" width="210">
  <img src="docs/screenshots/transit-compact.webp" alt="Public transport journey with a route map, travel time, and transfers" width="210">
</p>

## Features

- **Offline maps and search.** Download regions, find addresses and saved places,
  and switch between map and full-screen results with the same filters.
- **Navigation.** Plan driving, cycling, and walking routes offline, add stops,
  and download voices for spoken guidance.
- **Public transport.** Compare journeys with Transitous or optional HERE
  integration, check departures, and use available offline transport data.
- **Save, share, and edit.** Keep favourite places and tracks, share locations and
  journeys, and sign in to OpenStreetMap to improve the map.
- **Mangrove reviews.** Read reviews from downloaded maps, refresh the place you
  open, filter results by rating, and write drafts offline. Sign in with
  OpenStreetMap to publish and manage reviews.

## Installation

- **Harpoon.** Install the package for your phone from the [Harpoon releases](https://github.com/JuhaniLehtimaeki/Harpoon/releases/latest).
  In Harpoon, choose **Add app**, enter `https://github.com/newuser124531/atlasfish`
  and choose **Install**. For updates, tap **Check now** and **Update**.
  If you already have the original `atlasfish` package, follow the
  [one-time switch to the Harbour package](INSTALL.md#switch-from-the-original-atlasfish-package).
- **GitHub.** Download the `.aarch64.rpm` from the [latest stable release](https://github.com/newuser124531/atlasfish/releases/latest)
  and open it on the phone. See [Installation and updates](INSTALL.md) for package verification.

## Getting Started

Download a region in **Settings → Offline maps**, then tap **Where to?** to find
a place or start planning a route. The illustrated guide covers
[map search](docs/user-guide.md#search-and-opening-hours),
[route planning](docs/user-guide.md#plan-a-route) and
[public transport](docs/user-guide.md#compare-public-transport-journeys).

## Development and maintenance

I want to be transparent about my work on this app.

- I developed my contributions with AI assistance.
- I'm not a software developer by profession.
- I will maintain and update Newuser Atlas.

That disclosure applies to my contributions.

Newuser Atlas is provided as is, without warranty, subject to its licence and
applicable law. External map, review, and transport services can change.
Please report reproducible problems through [GitHub Issues](https://github.com/newuser124531/atlasfish/issues).

Thanks to everyone who tested Newuser Atlas and shared feedback on positioning,
navigation, voice guidance, and the interface. [Sailfish OS forum thread](https://forum.sailfishos.org/t/atlasfish-maps-voice-navigation-and-public-transport-for-sailfish-os/37709)

## Credits and licence

Newuser Atlas builds on CoMaps and its native Sailfish port, with roots in Organic
Maps. It is an independent, unofficial, and unendorsed project.
[CoMaps](https://codeberg.org/comaps/comaps) · [Native Sailfish port](https://tangled.org/snatch.dk/comaps-sailfish)

Map data © OpenStreetMap contributors. Mangrove supplies contributed reviews.
Transitous and optional HERE provide online journey planning. Use of external
services and data is subject to their terms, licences, and applicable law.
Trademarks and media rights belong to their respective owners.
[OpenStreetMap licence](https://www.openstreetmap.org/copyright) · [Mangrove licences](https://open-reviews.net/about/open-data/) · [Transitous](https://transitous.org/) · [HERE terms](https://legal.here.com/terms)

Built with Sailfish Silica, Qt 5, and the CoMaps C++ engine. Newuser Atlas application
code is licensed under Apache-2.0. Bundled components retain their own licences.
[Licence](LICENSE) · [NOTICE](NOTICE) · [Third-party notices](THIRD_PARTY_NOTICES.md)

## Documentation

| Using Newuser Atlas | Developing Newuser Atlas |
|---|---|
| [Installation and updates](INSTALL.md) | [Build and release](BUILDING.md) |
| [User guide](docs/user-guide.md) | [Architecture](docs/architecture.md) |
| [Screenshots](docs/screenshots/README.md) | [Maintenance](docs/release-readiness.md) |
| [Language coverage](docs/localisation.md) | [Dependencies](docs/dependencies.md) |
| [Compatibility](INSTALL.md#compatibility) · [Known issues](KNOWN_ISSUES.md) | [Contributing](CONTRIBUTING.md) |
| [Privacy](PRIVACY.md) | [Security](SECURITY.md) |

[Changelog](CHANGELOG.md) · [Third-party notices](THIRD_PARTY_NOTICES.md)
