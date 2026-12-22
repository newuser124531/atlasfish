# Installation and updates

AtlasFish packages target ARM64 Sailfish OS devices. Download the RPM and its
matching SHA-256 file from the [releases page](https://github.com/newuser124531/atlasfish/releases).

## Update with Harpoon

1. Open AtlasFish in Harpoon. To add it, use the [GitHub repository](https://github.com/newuser124531/atlasfish).
2. For test builds, enable **Include prereleases** in AtlasFish’s Harpoon settings.
3. Select **Check now**, confirm the version and ARM64 package, then tap **Update**.

The 0.6.0-7 prerelease uses tag `v0.6.0-7` and package
`atlasfish-0.6.0-7.aarch64.rpm`. The stable channel stays separate.

## Install a package manually

For example, verify the 0.6.0-7 prerelease with both files in one directory.

```bash
shasum -a 256 -c atlasfish-0.6.0-7.aarch64.rpm.sha256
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
