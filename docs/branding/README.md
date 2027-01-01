# Newuser Atlas artwork

The editable [teal compass rose SVG](atlasfish.svg) is the source artwork. The Sailfish
launcher label is **Atlas**. The cover and About screen use the same compass rose.
The `atlasfish` asset filenames match the installed package layout.

To regenerate the 86, 108, 128, and 172 px launcher icons, 512 px branding image,
and Newuser Atlas wordmark, run the following from the repository root with
Python 3, ImageMagick, Inkscape 1.x, and DejaVu Sans installed. The WebP is a preview export.

```sh
python3 render_app_icons.py
```

The RPM uses the committed PNG exports. Check the 86 px icon at actual size and
on both light and dark backgrounds after changing the artwork. Refresh the
[provenance inventory](../provenance.md#recheck) and release checksums before
publication.

## Attribution and terms

The Sailfish icon base derives from Jolla’s **Sailfish Apps icon template** under
[Creative Commons Attribution 3.0 Unported](https://creativecommons.org/licenses/by/3.0/).
The base adapts the template camera shape. See the [artwork licence](../CC-BY-3.0.txt). The app uses a teal compass
rose, new colours, and a Newuser Atlas wordmark. The foreground artwork and
rendering script use the repository’s [Apache 2.0 licence](../../LICENSE).
Jolla and Sailfish are their owners’ trademarks.
[Original app-icon template and guidance](https://sailfishos.org/design/icons/)
