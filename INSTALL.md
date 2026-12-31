# Installation and updates

## Compatibility

The GitHub RPM targets ARM64 (`aarch64`) Sailfish OS phones. Local package
builds use the Sailfish OS 5.2.0.15 ARM64 SDK. The
[device validation record](docs/production-validation.md) identifies the
packages and scenarios already tested. See [Known issues](KNOWN_ISSUES.md)
for current limitations.

## Install with Harpoon

1. Install the package for your Sailfish OS version and architecture from the
   [Harpoon releases](https://github.com/JuhaniLehtimaeki/Harpoon/releases/latest).
2. In **Harpoon → Add app**, enter `https://github.com/newuser124531/atlasfish`.
3. Open **Newuser Atlas**, review the package and choose **Install**. For an update,
   choose **Check now** and **Update**.

Harpoon follows stable releases by default. For **Newuser Atlas 1.0.9**, enable
prereleases for the app and choose **Check now → Update**. Harpoon may still
list the entry as AtlasFish. In the Sailfish launcher, open **Atlas**. An
installed `harbour-atlasfish` package upgrades in place with your existing maps,
saved places, settings, and accounts.

### Switch from the original AtlasFish package

Jolla’s Harbour package naming rules required the change from `atlasfish` to
`harbour-atlasfish`. This is a one-time switch.

1. Back up or export your saved places and tracks in Newuser Atlas, then uninstall
   the original `atlasfish` app.
2. Open the **Newuser Atlas** entry in Harpoon. Go to **App settings → Show advanced
   settings → Allow a different package name**, and enable it.
3. Choose **Check now**, then **Install**. The ARM64 Harbour release uses the
   `harbour-atlasfish` package name.

## Install directly from GitHub

Download the ARM64 RPM and its matching checksum from the
[latest stable release](https://github.com/newuser124531/atlasfish/releases/latest).
Verify both files from the same directory on your computer, then transfer the
RPM to the phone and open it to install.

```bash
shasum -a 256 -c harbour-atlasfish-*.aarch64.rpm.sha256
```

If Sailfish prompts you to allow manually installed software, the setting is
under **Settings → Untrusted software**. Updates using the same package name
keep downloaded maps, settings, saved places, voices, and review drafts. Follow
the backup and uninstall steps above when changing package names.

## First launch

Download a region under **Settings → Offline maps**. Allow location access if
you want to start routes from your current position. Read place reviews on the
place card or choose **Route to** to plan a trip. See the [illustrated user guide](docs/user-guide.md)
and [review guide](docs/mangrove.md). If you are switching from the earlier
CoMaps-based app, follow the [migration guide](docs/migration.md).
