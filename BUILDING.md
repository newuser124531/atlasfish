# Building AtlasFish

For the stable Harbour package, see [Build and publish the Harbour release](docs/harbour-build.md).

AtlasFish uses Qt 5, Silica, and the native CoMaps rendering and routing core.
Build the ARM64 application inside a Sailfish SDK target with GCC 13 or newer,
CMake 3.22.1 or newer, Ninja, and the platform development packages listed in
[ci/build-native.sh](ci/build-native.sh). The core requires C++23.

## Prepare the source

From the repository root:

```bash
python3 prepare_source.py ../atlasfish-work/source --voice-runtime /path/to/voice-inputs
python3 verify_source.py ../atlasfish-work/source
python3 audit_provenance.py
```

Use a new destination directory. The 1.0.8 release source ZIP includes CoMaps
Sailfish revision `cf7624006685c2c9bd6c94937939e7267a477c10` and its pinned
submodules. Preparation verifies the bundle checksum and the Git revisions,
then applies the manifest-verified AtlasFish files and dependency plan.
Use the named source ZIP asset to obtain the bundle. [AtlasFish 1.0.8](https://github.com/newuser124531/atlasfish/releases/tag/v1.0.8)

`source/` contains the application and managed core changes. It is combined with
the pinned upstream checkout; it is not a standalone copy of the whole CoMaps
repository. `source-manifest.json` checks every distributed managed file.
`verify_source.py` also checks those files in a prepared build tree and refuses
local modifications. Use a separate development tree for changes in progress.

## Local ARM64 build

Extract the release source ZIP into a new directory under `~/Developer` and
run the Harbour build from the extracted project.

```bash
ATLASFISH_HARBOUR=1 bash ci/build-local.sh
```

The parent directory receives `build/output/harbour-atlasfish-1.0.8-1.aarch64.rpm`,
the checksum, the Harbour validation log, and the release review archive. The
build restores CoMaps from the source bundle. Network access is used for the
Jolla SDK packages, the pinned Harbour validator, and the other verified build
inputs. The disposable container uses the installed Sailfish ARM64 image.

The [registered AtlasFish client](docs/mangrove.md) is compiled in by default. Leave `ATLASFISH_MANGROVE_CLIENT_ID` unset for standard builds. Forks can override the public UUID in a fresh extraction. Never pass an access token or personal credential to the build.

## Speech and generated resources

The reviewed voice-input directory contains `comapsfish-neural-tts`, `model/`
and `notices/`. The build installs the runtime as `atlasfish-neural-tts`.
Preserve the original model cards and engine and dependency licences.
[Voice guidance](docs/voices.md) describes supported model families.

The GitHub Actions build workflow obtains these binary speech inputs and common
assets from the public 0.5.4 RPM, verifies its SHA-256 before extraction and
records the copied files in `bootstrap-inputs.json`. The same inputs can be
prepared locally with `ci/prepare-inputs.py` after extracting the verified RPM.
Application code is compiled from source. The build replaces the bootstrap map
catalogue, type tables, drawing rules, and symbol sheets using the separately
verified [map resource archive](docs/map-data.md).

For a local build, generate the remaining resources with the pinned native
port's prerequisites installed. `build.sh` installs the matching map resources
before compiling:

```bash
cd ../atlasfish-work/source
bash configure.sh --skip-map-download --skip-generate-symbols --skip-generate-drules
```

## Compile and package

On a Mac with the configured Sailfish ARM64 Docker image already installed,
run `bash ci/build-phone-test.sh /path/to/new/work-directory` from this
checkout or the source ZIP. It uses the pinned local image and writes the
test RPM and checksum under the work directory's `output/`.

Inside the configured Sailfish ARM64 SDK target:

```bash
bash /path/to/atlasfish/build.sh /path/to/atlasfish-work
```

`build.sh` verifies the current source and dependencies, compiles the application,
stages resources and notices, runs native library API checks, and creates the RPM.
It then scans the final package headers and decompressed payload. A failed final
check stops the build and retains its report in the packaging directory.

The workspace receives `build/` and a timestamped `packaging-1.0.8-*` directory.
The package directory contains the RPM, source and dependency records, licence
inventory and final audit reports. Installed directories use mode 0755 and
notices use mode 0644; private review reports retain the build's restrictive umask.

## Automated build

The **Build AtlasFish RPM** workflow runs on manual dispatch. It fetches the
bundled source ZIP for a checkout that records the CoMaps bundle checksum,
verifies that checksum, and retains the RPM and reports as a build artifact.
The Harbour prerelease and stable promotion are documented in the
[Harbour release guide](docs/harbour-build.md).

See [testing](TESTING.md), [architecture](docs/architecture.md) and the
[release process](docs/release-readiness.md).
