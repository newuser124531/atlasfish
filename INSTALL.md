# Installation and updates

## Compatibility

The GitHub package targets ARM64 (`aarch64`) Sailfish OS phones. Build checks
use the Sailfish OS 5.2.0.15 ARM64 SDK. See the [device validation record](docs/production-validation.md)
for the hardware, software and package tested, and [Known issues](KNOWN_ISSUES.md)
for limitations that affect everyday use.

## Install with Harpoon

1. On the phone, install the package that matches your Sailfish OS version and
   architecture from the [Harpoon releases](https://github.com/JuhaniLehtimaeki/Harpoon/releases/latest).
2. Open **Harpoon → Add app** and enter `https://github.com/newuser124531/atlasfish`.
3. Open **AtlasFish**, check the package details and choose **Install**. For an
   update, choose **Check now** and **Update**.

Stable updates are available with the default release setting. Enable
**Include prereleases** only if you want early test builds.

## Install directly from GitHub

Open the [latest stable release](https://github.com/newuser124531/atlasfish/releases/latest)
and download the `.aarch64.rpm`. Download its matching `.sha256` file to verify
the package on your computer before transferring it to the phone. For 0.6.0-8,
run the following from the directory containing both files.

```bash
shasum -a 256 -c atlasfish-0.6.0-8.aarch64.rpm.sha256
```

Open the RPM on the phone and follow Sailfish OS’s installation prompts. If
the phone asks to allow manually installed software, find the setting under
**Settings → Untrusted software**. Updates installed over AtlasFish retain
downloaded maps, settings, saved places, voices and review drafts.

## First launch

Allow location access when you want directions from your current position.
Download a region under **Settings → Offline maps**. Open a place card to
read its reviews, or tap **Route to** and choose a travel mode. Online
transport, map downloads and live review refresh need connectivity.

See the [illustrated user guide](docs/user-guide.md) and [review guide](docs/mangrove.md).
If you are coming from the earlier CoMaps-based app, follow the [migration guide](docs/migration.md).
