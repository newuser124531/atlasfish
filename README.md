# AtlasFish

AtlasFish brings offline maps, voice navigation, public transport directions and
**Mangrove place reviews** to ARM64 Sailfish OS devices.

<p>
  <img src="docs/screenshots/02-driving-route.png" alt="Driving route with turn directions" width="220">
  <img src="docs/screenshots/04-transit-alternatives.png" alt="Public transport journey alternatives" width="220">
</p>

The screenshots show an earlier interface. New screenshots for 0.6.0 are pending.

## Features

- **Mangrove reviews.** Read reviews from downloaded maps, refresh the selected
  place online, filter search by rating, and write drafts offline. Sign in with
  OpenStreetMap to publish and manage your reviews. See the [review guide](docs/mangrove.md).
- **Offline maps and search.** Download regions, search addresses and saved
  places, and switch between list and map results with the same filters.
- **Navigation.** Plan driving, cycling and walking routes offline. Download
  voices for spoken guidance and save favourite places and tracks.
- **Public transport.** Compare journeys with Transitous or optional HERE
  integration and use available offline transport data. Coverage varies by region.
- **OpenStreetMap editing.** Sign in to improve the map from a place card.

## Installation

- **Harpoon.** Install the RPM for your phone from the [Harpoon releases](https://github.com/JuhaniLehtimaeki/Harpoon/releases/latest). In Harpoon, choose **Add app**, enter `https://github.com/newuser124531/atlasfish`, and tap **Install**. For an existing installation, select **Check now** and **Update**.
- **GitHub.** Open the [latest stable release](https://github.com/newuser124531/atlasfish/releases/latest) on your phone, download the `.aarch64.rpm` and open it to install. The [installation guide](INSTALL.md) explains package verification and updates.

## Getting Started

Download a region in **Settings → Offline maps**. Try a category such as
**Restaurant**, then use **Rating** to narrow the results and tap a place’s
stars to read its reviews. The [illustrated user guide](docs/user-guide.md)
covers search, reviews, route planning and settings.

## Development and maintenance

I want to be transparent about my work on this app.

- I developed my contributions with AI assistance.
- I'm not a software developer by profession.
- I will maintain and update AtlasFish.

That disclosure applies to my contributions.

AtlasFish is provided as is, without warranty, subject to the terms of its
licence and applicable law. Map, review and transport services can change, so
compatibility takes ongoing maintenance. Please report reproducible problems
through [GitHub Issues](https://github.com/newuser124531/atlasfish/issues).

Thanks to everyone on the Sailfish OS forum who tested AtlasFish and shared
feedback on positioning, navigation, voice guidance and the interface.
[AtlasFish forum thread](https://forum.sailfishos.org/t/atlasfish-maps-voice-navigation-and-public-transport-for-sailfish-os/37709)

## Credits and licence

AtlasFish builds on CoMaps and its native Sailfish port, with roots in Organic
Maps. It is an independent, unofficial and unendorsed project.
[CoMaps](https://codeberg.org/comaps/comaps) · [Native Sailfish port](https://tangled.org/snatch.dk/comaps-sailfish)

Map data © OpenStreetMap contributors. Reviews are contributed through
Mangrove. Transitous and optional HERE provide online journey planning.
Use of external services and data is subject to their applicable terms,
data licences and applicable law. Trademarks and media rights belong to
their respective owners.
[OpenStreetMap copyright and licence](https://www.openstreetmap.org/copyright) ·
[Mangrove review licences](https://open-reviews.net/about/open-data/) ·
[Transitous](https://transitous.org/) ·
[HERE terms](https://legal.here.com/terms)

Built with Sailfish Silica, Qt 5 and the CoMaps C++ engine. AtlasFish
application code is licensed under Apache-2.0. Bundled components and data
retain their own licences.
[Licence](LICENSE) · [NOTICE](NOTICE) · [Third-party notices](THIRD_PARTY_NOTICES.md)

## Documentation

| Using AtlasFish | Developing AtlasFish |
|---|---|
| [Installation and updates](INSTALL.md) | [Build and release](BUILDING.md) |
| [User guide](docs/user-guide.md) | [Architecture](docs/architecture.md) |
| [Screenshots](docs/screenshots/README.md) | [Maintenance](docs/release-readiness.md) |
| [Language coverage](docs/localisation.md) | [Dependencies](docs/dependencies.md) |
| [Compatibility](INSTALL.md#compatibility) · [Known issues](KNOWN_ISSUES.md) | [Contributing](CONTRIBUTING.md) |
| [Privacy](PRIVACY.md) | [Security](SECURITY.md) |

[Changelog](CHANGELOG.md) · [Third-party notices](THIRD_PARTY_NOTICES.md)
