# Installation and updates

AtlasFish packages target ARM64 Sailfish OS devices. Download the RPM and its
matching SHA-256 file from the [releases page](https://github.com/newuser124531/atlasfish/releases).

## Install a package

Verify the download before transferring it to the phone:

```bash
shasum -a 256 -c atlasfish-0.5.4-1.aarch64.rpm.sha256
```

Open the RPM on the phone and follow Sailfish OS's installation prompts.
Alternatively, use your preferred GitHub release installer with the project URL.
Updates retain application settings, downloaded maps, saved places and voices.

## First launch

Allow location access when you want directions from your current position.
Download the maps you need, review the navigation preferences and preview the
selected voice. When location is unavailable, choose a route origin manually.

The [illustrated user guide](docs/user-guide.md) shows the map controls,
**Settings → Offline maps**, voice selection and route planning screens.

Online public transport and map downloads need connectivity. HERE and
OpenStreetMap features use their respective account or provider settings.

Keep enough free storage for downloaded archives, extracted models and map
updates. See [migration](docs/migration.md) for data from the earlier application,
[routing](docs/routing.md) for directions and [known issues](KNOWN_ISSUES.md) for
current limitations.
