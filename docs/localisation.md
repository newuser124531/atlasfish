# Languages and localisation

Choose the interface language in Settings → Language. Follow system is the
default; an explicit selection applies after restarting the application.
Map labels, voice, distance units, and time formatting have separate settings.

## Supported interface choices

| Application code | Language | Qt formatting locale |
|---|---|---|
| `en` | English | `en_GB` |
| `ar` | العربية | `ar` |
| `eu` | Euskara | `eu_ES` |
| `bn` | বাংলা | `bn_BD` |
| `bg` | Български | `bg_BG` |
| `ca` | Català | `ca_ES` |
| `zh-Hans` | 普通话（简体） | `zh_CN` |
| `zh-Hant` | 國語（繁體・台灣） | `zh_TW` |
| `zh-HK` | 中文（繁體・香港） | `zh_HK` |
| `yue` | 粵語 | `zh_HK` |
| `hr` | Hrvatski | `hr_HR` |
| `cs` | Čeština | `cs_CZ` |
| `da` | Dansk | `da_DK` |
| `nl` | Nederlands | `nl_NL` |
| `et` | Eesti | `et_EE` |
| `fi` | Suomi | `fi_FI` |
| `fr` | Français | `fr_FR` |
| `gl` | Galego | `gl_ES` |
| `de` | Deutsch | `de_DE` |
| `el` | Ελληνικά | `el_GR` |
| `he` | עברית | `he_IL` |
| `hi` | हिन्दी | `hi_IN` |
| `hu` | Magyar | `hu_HU` |
| `id` | Bahasa Indonesia | `id_ID` |
| `it` | Italiano | `it_IT` |
| `ja` | 日本語 | `ja_JP` |
| `ko` | 한국어 | `ko_KR` |
| `lv` | Latviešu | `lv_LV` |
| `lt` | Lietuvių | `lt_LT` |
| `ms` | Bahasa Melayu | `ms_MY` |
| `nb` | Norsk bokmål | `nb_NO` |
| `fa` | فارسی | `fa_IR` |
| `pl` | Polski | `pl_PL` |
| `pt` | Português | `pt_PT` |
| `ro` | Română | `ro_RO` |
| `ru` | Русский | `ru_RU` |
| `sr` | Српски | `sr_RS` |
| `sk` | Slovenčina | `sk_SK` |
| `sl` | Slovenščina | `sl_SI` |
| `es` | Español | `es_ES` |
| `sw` | Kiswahili | `sw_TZ` |
| `sv` | Svenska | `sv_SE` |
| `th` | ไทย | `th_TH` |
| `tr` | Türkçe | `tr_TR` |
| `uk` | Українська | `uk_UA` |
| `ur` | اردو | `ur_PK` |
| `vi` | Tiếng Việt | `vi_VN` |

## Formatting and fallback

The application uses stable language codes for saved preferences, catalogues and
voice selection. Legacy aliases are normalised when the application starts.
Qt formatting locales determine dates, numbers, and text direction; upstream
resources and voice assets can use their own locale identifiers.

Translation coverage varies by catalogue and feature. Missing text falls back to
the reference language. Selecting an interface language does not install a voice
or provide missing road-instruction phrases. See [voice guidance](voices.md).

## Maintaining translations

Keep the selector, locale list, allowlist, shared text catalogues, and voice codes
in sync. Preserve `%@`, positional placeholders, and plural behaviour. Validate
text fit, shaping, and right-to-left layout on the device.

Run `python3 tests/test_locales.py` before compiling. It checks all 159 shared
labels in 47 languages. The storage and location labels require English,
Spanish and Portuguese. Travel mode, map results, repeat direction and turn
review also require Catalan, German, and French. The app uses English for
missing translations of these feature labels.

`verify_locales.py` repeats the checks on the staged selector and catalogues.
`locale-report.txt` records the result used by publication checks.
[localisation-audit.json](localisation-audit.json) is a working inventory of
literal strings for translation review.
