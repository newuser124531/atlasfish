# Newuser Atlas

<img src="source/sailfish/icons/172x172/atlasfish.png" width="96" height="96" alt="Newuser Atlas icon">

Newuser Atlas (formerly AtlasFish) provides offline maps, voice navigation, and
public transport directions for ARM64 Sailfish OS devices. The launcher shows
**Atlas** and the RPM package name is `harbour-atlasfish`.

*New screenshots are pending.*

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

### Harpoon

1. Download the Harpoon RPM for your device from [Harpoon releases](https://github.com/JuhaniLehtimaeki/Harpoon/releases), then open it in Sailfish OS to install Harpoon.
2. Open Harpoon, pull down the app list, choose **Add app** and enter `https://github.com/newuser124531/harbour-atlas`.
3. Select Newuser Atlas and choose **Install** or **Update**. For test builds, enable **Include prereleases** for the entry and refresh it.

### GitHub directly

Open [GitHub Releases](https://github.com/newuser124531/harbour-atlas/releases), choose the release or prerelease you want and download the `harbour-atlasfish` RPM for your device. Verify it against the checksum supplied with that release and open it in Sailfish OS to install it.

If you still have the original `atlasfish` RPM, follow the one-time switch to the Harbour package. [Installation and migration instructions](INSTALL.md#switch-from-the-original-atlasfish-package)

[Installation and updates](INSTALL.md)

## Getting Started

Download a region in **Settings → Offline maps**, then tap **Where to?** to find
a place or start planning a route. The illustrated guide covers
[map search](docs/user-guide.md#search-and-opening-hours),
[route planning](docs/user-guide.md#plan-a-route) and
[public transport](docs/user-guide.md#compare-public-transport-journeys).

[User guide](docs/user-guide.md)

[App screenshots](docs/screenshots/README.md)

## Development and maintenance

I want to be transparent about my work on this app:

- I developed my contributions with AI assistance.
- I'm not a software developer by profession.
- I will maintain and update Newuser Atlas.

That disclosure applies to my contributions.

Newuser Atlas is provided as is, without warranty, to the extent permitted by applicable law. The [licence](LICENSE) sets out the warranty and liability terms.

Please report reproducible problems through [GitHub Issues](https://github.com/newuser124531/harbour-atlas/issues). Include the app version, Sailfish OS version and steps to reproduce. Remove credentials and private account information before posting.

CoMaps CDN authorisation is pending. Follow the [map delivery and attribution notes](docs/cdn-compliance.md#distribution) when planning distribution.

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

The app icon adapts Jolla’s Sailfish icon template under Creative Commons Attribution 3.0. [Artwork and attribution](docs/BRANDING.md)

## Documentation

[Documentation index](docs/README.md) · [Using Newuser Atlas](docs/USING.md) · [Developing Newuser Atlas](docs/DEVELOPING.md)

| Using Newuser Atlas | Developing Newuser Atlas |
| --- | --- |
| [Installation and updates](INSTALL.md) | [Build and release](BUILDING.md) |
| [User guide](docs/user-guide.md) | [Architecture](docs/architecture.md) |
| [Screenshots](docs/screenshots/README.md) | [Maintenance](docs/release-readiness.md) |
| [Language coverage](docs/localisation.md) | [Dependencies](docs/dependencies.md) |
| [Compatibility](INSTALL.md#compatibility) · [Known issues](KNOWN_ISSUES.md) | [Contributing](CONTRIBUTING.md) |
| [Privacy](PRIVACY.md) | [Security](SECURITY.md) |

[Changelog](CHANGELOG.md) · [Third-party notices](THIRD_PARTY_NOTICES.md)
