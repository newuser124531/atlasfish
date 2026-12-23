# Third-party notices

AtlasFish application code is licensed under Apache-2.0. The RPM also contains
components with their own terms. Its application-level licence field does not
relicense those components.

## Reviews

Place reviews are supplied by [Mangrove](https://mangrove.reviews/) contributors through CoMaps downloads or optional live requests. Attribution belongs to the individual contributors. The [Open Reviews standard](https://open-reviews.net/standard/) uses [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) by default. A contributor can specify [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) or [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/). Preserve the source licence, credit and change information when redistributing review content.

## Map and native application components

CoMaps, the native Sailfish port, map resources, fonts and icons retain their
original notices. See [NOTICE](NOTICE), the
[file-level provenance report](docs/provenance.md), the pinned upstream source and the
application's About/licences page. OpenStreetMap data is credited separately in
the application. Expat, FreeType and HarfBuzz notice files are installed with the
package; their exact revisions are recorded in [dependency maintenance](docs/dependencies.md).

## Sailfish theme icons

Silica supplies the [platform icons](https://sailfishos.org/develop/docs/jolla-ambient/)
at runtime. AtlasFish refers to them by name, including `icon-m-events` for
**List** and **Reviews**, and `icon-m-location` for **Map**. These theme assets
remain on the device under their original terms. The source kit and RPM
contain no copies of these two icons.

The glyphs under `source/sailfish/qml/pages/glyphs/` are original AtlasFish
artwork under Apache-2.0. Silica applies the current ambience colours at runtime.

## Launcher artwork

The revised launcher background uses Jolla's Sailfish Apps icon template under
[CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). The teal colour and
navigation/fish foreground are AtlasFish adaptations. The template geometry
retains its own terms; the foreground remains Apache-2.0. See
[artwork sources and attribution](docs/branding/README.md). The revised artwork
is included in RPM 0.5.4-3; earlier packages retain their original artwork.

## Bundled speech

Speech synthesis runs in a separate executable. Its components include Sherpa-ONNX
(Apache-2.0), ONNX Runtime (MIT), Piper phonemization code (MIT) and eSpeak NG
(GPL-3.0-or-later). The speech executable incorporating eSpeak is distributed
under GPL-3.0-or-later, with original component terms and notices retained. GCC
runtime notices include the GCC Runtime Library Exception. This does not change
the licence of the separate AtlasFish application sources.

The Cori model is supplied with its original model card. The Piper voice
repository declares MIT licensing; the model card separately identifies the
training recordings as public-domain LibriVox recordings. Keep these records
with the model rather than treating the dataset statement as a licence for every
speech component.

Original notices and model metadata are retained in [third-party/speech](third-party/speech).
Source-relative links in copied notices refer to files in their original source
archives. The [speech source archive](https://github.com/newuser124531/atlasfish/releases/download/v0.5.4/atlasfish-0.5.4-speech-sources.zip)
accompanies the unchanged runtime used in 0.5.4 and 0.6.0. It
contains the recorded engine, phonemizer, eSpeak and ONNX Runtime source archives,
additional dependency sources, build instructions, source URLs and checksums.
See [speech source directions](docs/speech-sources.md) and
[SOURCES.json](third-party/speech/SOURCES.json).

The build installs the collected speech notices for the in-app licences page.
Optional voice packs can have different licences; inspect each pack's model card
and licence before redistribution.
