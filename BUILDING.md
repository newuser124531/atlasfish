# Building AtlasFish

For the 1.0.1 Harbour test package, see [Harbour prerelease](docs/harbour-build.md).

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

The destination must be new. Preparation fetches native-port revision
`cf7624006685c2c9bd6c94937939e7267a477c10`, initialises its pinned submodules,
installs the manifest-verified application files and applies the dependency plan.
The map-generation-only osmctools submodule is excluded from client builds.

`source/` contains the application and managed core changes. It is combined with
the pinned upstream checkout; it is not a standalone copy of the whole CoMaps
repository. `source-manifest.json` checks every distributed managed file.
`verify_source.py` also checks those files in a prepared build tree and refuses
local modifications. Use a separate development tree for changes in progress.

## Local ARM64 build

Extract the source ZIP into a new directory under `~/Developer`. Run `bash ci/build-local.sh` from the extracted project. The parent directory receives `build/output/atlasfish-1.0.1-1.aarch64.rpm`, the checksum, and the release review archive. The script verifies the distributed files, reuses a copy of a compatible verified build when available, or prepares the pinned checkout in the existing image. Network access is required for SDK repositories, missing dependencies and validation. The official 5.2.0.15 hotfix index is disabled in the disposable container. The script never uploads the build.

The [registered AtlasFish client](docs/mangrove.md) is compiled in by default. Leave `ATLASFISH_MANGROVE_CLIENT_ID` unset for standard builds. Forks can override the public UUID in a fresh extraction. Never pass an access token or personal credential to the build.

### Publishing the archived 1.0.0 stable release

The 1.0.0 maintainer ZIP includes a sibling `publisher/` directory with the release
commit ID and a Git bundle based on `v0.6.0-10`. Extract both directories together.
With GitHub CLI authenticated for this repository, run `bash ci/publish-release.sh`
from the source directory. It verifies the local ARM64 build, fast-forwards
`main`, and pushes `v1.0.0` for RPM version `1.0.0-1`. The GitHub draft becomes stable once the
downloaded assets match the local files. Rerun from the same workspace to
resume an interrupted upload.

The public GitHub source ZIP contains the tagged source and the local build
scripts. It excludes the maintainer bundle, private reports, and build cache.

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

The workspace receives `build/` and a timestamped `packaging-1.0.1-*` directory.
The package directory contains the RPM, source and dependency records, licence
inventory and final audit reports. Installed directories use mode 0755 and
notices use mode 0644; private review reports retain the build's restrictive umask.

## Automated build

Changes to native source, voice inputs, tests, or build tooling on `main` run
**Build AtlasFish RPM** automatically; it can also be started manually. The build
has read access to repository contents and retains the package and reports as an
artifact for seven days. **Publish validated AtlasFish RPM** runs after a successful
`main` build. It checks the exact RPM checksum, final package reports and real
voice synthesis results, creates a draft with the RPM and downloadable ZIPs,
verifies downloaded asset checksums, then publishes it as stable. Existing tags and release
assets are never replaced. The publication workflow can also take a successful
build run ID manually. Update its release identifiers when preparing a new version.

The workflow requires an ARM64 runner with Docker. It records the resolved SDK
container digest. The source cache key includes the application manifest,
dependency pins and voice lock; a restored cache is verified before use.

See [testing](TESTING.md), [architecture](docs/architecture.md) and the
[release process](docs/release-readiness.md).
