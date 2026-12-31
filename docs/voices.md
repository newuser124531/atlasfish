# Voice guidance

Open Settings → Voice and audio to download, preview, and select a voice. English
Cori is an optional pack. Visual guidance starts as soon as a route is ready,
and spoken instructions are available once a compatible voice is installed.

The [voice screen in the illustrated guide](user-guide.md#voices-and-language)
shows installed and available packs. The check mark identifies the selected
installed voice; download sizes are examples and can change between catalogue
versions. **Voice Instructions** controls spoken guidance.

Voice selection follows the application language by default and can be changed
independently. Installed models synthesise speech locally. If a matching voice
is unavailable, road guidance can fall back to installed English. Where no road
voice is available, visual turn instructions continue.

Newuser Atlas uses Sailfish navigation audio focus for each installed-voice prompt.
Sailfish manages the interruption and resumption of supported media players.

## Voice catalogue

The catalogue describes supported download candidates and their upstream sources.
Actual installation availability depends on publisher metadata, checksums and
runtime compatibility.

| Language | Voice | Pack type |
|---|---|---|
| English (`en`) | [Cori](https://huggingface.co/rhasspy/piper-voices/blob/main/en/en_GB/cori/medium/MODEL_CARD) | piper |
| Português (`pt`) | [Tugão](https://huggingface.co/rhasspy/piper-voices/blob/main/pt/pt_PT/tug%C3%A3o/medium/MODEL_CARD) | piper |
| Español (`es`) | [Davefx](https://huggingface.co/rhasspy/piper-voices/blob/main/es/es_ES/davefx/medium/MODEL_CARD) | piper |
| Català (`ca`) | [Ona](https://huggingface.co/rhasspy/piper-voices/blob/main/ca/ca_ES/upc_ona/medium/MODEL_CARD) | piper |
| Français (`fr`) | [Siwis](https://huggingface.co/rhasspy/piper-voices/blob/main/fr/fr_FR/siwis/medium/MODEL_CARD) | piper |
| Deutsch (`de`) | [Thorsten](https://huggingface.co/rhasspy/piper-voices/blob/main/de/de_DE/thorsten/medium/MODEL_CARD) | piper |
| Italiano (`it`) | [Paola](https://huggingface.co/rhasspy/piper-voices/blob/main/it/it_IT/paola/medium/MODEL_CARD) | piper |
| Nederlands (`nl`) | [Alex](https://huggingface.co/rhasspy/piper-voices/blob/main/nl/nl_NL/alex/medium/MODEL_CARD) | piper |
| Suomi (`fi`) | [Harri](https://huggingface.co/rhasspy/piper-voices/blob/main/fi/fi_FI/harri/medium/MODEL_CARD) | piper |
| Svenska (`sv`) | [Alma](https://huggingface.co/rhasspy/piper-voices/blob/main/sv/sv_SE/alma/medium/MODEL_CARD) | piper |
| Русский (`ru`) | [Dmitri](https://huggingface.co/rhasspy/piper-voices/blob/main/ru/ru_RU/dmitri/medium/MODEL_CARD) | piper |
| Polski (`pl`) | [Gosia](https://huggingface.co/rhasspy/piper-voices/blob/main/pl/pl_PL/gosia/medium/MODEL_CARD) | piper |
| Українська (`uk`) | [Ukrainian TTS](https://huggingface.co/rhasspy/piper-voices/blob/main/uk/uk_UA/ukrainian_tts/medium/MODEL_CARD) | piper |
| 普通话 (`zh-Hans`) | [Huayan](https://huggingface.co/rhasspy/piper-voices/blob/main/zh/zh_CN/huayan/medium/MODEL_CARD) | piper |
| 粵語 (`yue`) | [Xiaomaiiwn](https://k2-fsa.github.io/sherpa/onnx/tts/all/) | lexicon |
| 日本語 (`ja`) | [Supertonic](https://github.com/supertone-inc/supertonic) | supertonic |
| 한국어 (`ko`) | [Supertonic](https://github.com/supertone-inc/supertonic) | supertonic |
| हिन्दी (`hi`) | [Priyamvada](https://huggingface.co/rhasspy/piper-voices/blob/main/hi/hi_IN/priyamvada/medium/MODEL_CARD) | piper |
| বাংলা (`bn`) | [Mimic 3](https://github.com/MycroftAI/mimic3-voices) | piper |
| Bahasa Indonesia (`id`) | [News](https://huggingface.co/rhasspy/piper-voices/blob/main/id/id_ID/news_tts/medium/MODEL_CARD) | piper |
| Tiếng Việt (`vi`) | [Vais1000](https://huggingface.co/rhasspy/piper-voices/blob/main/vi/vi_VN/vais1000/medium/MODEL_CARD) | piper |
| اردو (`ur`) | [Fasih](https://huggingface.co/rhasspy/piper-voices/blob/main/ur/ur_PK/fasih/medium/MODEL_CARD) | piper |
| العربية (`ar`) | [Kareem](https://huggingface.co/rhasspy/piper-voices/blob/main/ar/ar_JO/kareem/medium/MODEL_CARD) | piper |
| فارسی (`fa`) | [Amir](https://huggingface.co/rhasspy/piper-voices/blob/main/fa/fa_IR/amir/medium/MODEL_CARD) | piper |
| Türkçe (`tr`) | [Fettah](https://huggingface.co/rhasspy/piper-voices/blob/main/tr/tr_TR/fettah/medium/MODEL_CARD) | piper |
| Kiswahili (`sw`) | [Lanfrica](https://huggingface.co/rhasspy/piper-voices/blob/main/sw/sw_CD/lanfrica/medium/MODEL_CARD) | piper |

## Install and manage a voice

Select an available pack, review its source and notices, download it, and wait for
preparation to finish. The installer verifies the download, extracts required
model data and runs a synthesis probe. Preview the voice before using guidance.

A download requires room for both the archive and extracted files. Cancellation
cleans up temporary data. Downloaded models survive RPM updates. Use **Voice
storage** to choose a folder on the phone or a mounted microSD card. Newuser Atlas
uses a dedicated subfolder and moves installed packs on restart. Reinsert a
missing card and restart the app to use packs on it again. Models that share
assets can be removed together.

If a pack downloaded but failed preparation with 0.5.4-1, update to 0.5.4-2
and download it again. The earlier extractor rejected an upstream eSpeak
filename containing a space. No manual cleanup of voice data is needed.

A missing trusted publisher checksum disables installation. An existing
unverified pack can remain on disk without being available for selection.

## Road and public transport instructions

Speech models and instruction catalogues serve different purposes. Native road
turn prompts require a supported phrase catalogue as well as an available voice.
When road phrases are missing, the app can identify a voice as public transport
guidance only. Language quality and pronunciation should be checked on the device.

## Maintenance

The build locks release metadata in `voice-assets.lock.json` and stages the public
catalogue in the RPM. The current runtime is the pinned Sherpa-ONNX executable;
model-family support and layouts must match that runtime.

Model cards, notices, and training-data terms need review for the intended use.
Refer to the [model release](https://github.com/k2-fsa/sherpa-onnx/releases/tag/tts-models)
and [runtime documentation](https://k2-fsa.github.io/sherpa/onnx/tts/all/).
The bundled and downloaded notices are available through the application.

Use [testing](../TESTING.md) to check preparation, offline playback, language
selection and recovery. `voice-runtime-help.txt` records the CLI probe, while a
successful preview verifies actual synthesis and playback.
