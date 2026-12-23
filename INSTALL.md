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
3. Open **AtlasFish**, review the package and choose **Install**. For an update,
   choose **Check now** and **Update**.

The default release setting follows stable updates. Enable **Include prereleases**
if you want test builds.

## Install directly from GitHub

Download the ARM64 RPM and its matching checksum from the
[latest stable release](https://github.com/newuser124531/atlasfish/releases/latest).
Verify both files from the same directory on your computer, then transfer the
RPM to the phone and open it to install.

```bash
shasum -a 256 -c atlasfish-0.6.0-13.aarch64.rpm.sha256
```

If Sailfish prompts you to allow manually installed software, the setting is
under **Settings → Untrusted software**. An update installed over AtlasFish keeps
downloaded maps, settings, saved places, voices, and review drafts.

## First launch

Download a region under **Settings → Offline maps**. Allow location access if
you want to start routes from your current position. Read place reviews on the
place card or choose **Route to** to plan a trip. See the [illustrated user guide](docs/user-guide.md)
and [review guide](docs/mangrove.md). If you are switching from the earlier
CoMaps-based app, follow the [migration guide](docs/migration.md).
