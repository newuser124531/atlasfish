# Speech source materials

AtlasFish 0.6.0 reuses the speech runtime from 0.5.4. Download its
[corresponding sources](https://github.com/newuser124531/atlasfish/releases/download/v0.5.4/atlasfish-0.5.4-speech-sources.zip).
[SOURCES.json](../third-party/speech/SOURCES.json) records the upstream URLs, exact archive hashes and
sizes; original notices are included under `notices/` and in the repository.

## Recorded inputs

| Input | Source |
|---|---|
| Sherpa-ONNX | `k2-fsa/sherpa-onnx`, tag `v1.13.8` |
| eSpeak NG | `csukuangfj/espeak-ng`, commit `ed530aa113046142eb5115cf2fc9157854d0ffe1` |
| Piper phonemizer | `csukuangfj/piper-phonemize`, commit `f3ff95afc03640bc1399e113e83361192a2fafb4` |
| ONNX Runtime | `microsoft/onnxruntime`, tag `v1.28.2` |
| Other dependency archives | Exact versions and upstream download hashes in `SOURCES.json` |
| Cori model | Original model card and Piper voice-repository licence metadata |

The source archive includes the upstream CMake files and ARM64 static-build
workflow. To obtain an editable engine checkout with submodule source:

```bash
git clone --branch v1.13.8 --recurse-submodules https://github.com/k2-fsa/sherpa-onnx.git
```

Use `.github/workflows/aarch64-linux-gnu-static.yaml` for the upstream build
configuration. The `cmake/` files specify the fetched dependency versions and
checksums. In particular, `espeak-ng-for-piper.cmake` and `piper-phonemize.cmake`
identify the phonemizer sources. The corresponding source archives are supplied
in the companion, without Git history.

Sherpa's ARM64 build uses a prebuilt ONNX Runtime library. Its source archive is
also supplied. For an editable ONNX Runtime checkout, including its submodules:

```bash
git clone --branch v1.28.2 --recurse-submodules https://github.com/microsoft/onnxruntime.git
```

ONNX Runtime's `cmake/deps.txt` and `cmake/external/` specify its additional source
downloads. Its build scripts and dependency source URLs remain available in that
checkout and the supplied archive. A pinned snapshot of `onnxruntime-libs` build
helpers is included as a build reference, not as evidence of the historical
binary build configuration.

## Binary provenance and limits

The upstream ARM64 runtime archive has SHA-256
`d1c621ed68f2ff77738505ba0137b947141c27e431c12f266a6b4ba218e78a4e`.
Its `sherpa-onnx-offline-tts` executable has SHA-256
`1e6bedac91936163617a42c2b75065a0c7dc4ca8fc605bfd1af1ec7745d3f0d4`.
After RPM processing, `atlasfish-neural-tts` has SHA-256
`2cb589e61340279a407238973f065b5d4286d1efc512c7caa79105ecbde67706`.

All allocated, file-backed ELF sections match the upstream executable. RPM
processing removed `.comment` and updated section-name metadata; uninitialised
NOBITS sections have no file bytes to compare. This establishes the retained
upstream runtime contents, while a bit-for-bit rebuild from source has not been
established. The application build uses that upstream binary as an explicit
input. Review future runtime replacements independently.
