# AtlasFish artwork

The editable master is [atlasfish.svg](atlasfish.svg). It keeps AtlasFish's teal
palette and fish-shaped navigation arrow, fitted to the diagonal Sailfish base
with round upper-left and lower-right corners. The canvas is 86 × 86 units; the
background reaches from 0.3 to 85.7 on each axis. The hidden `guides` group shows
the inset outline used to position the symbol; keep it hidden when exporting.

The proportions follow the [Sailfish app-icon guidance](https://sailfishos.org/design/icons/)
and its linked icon story and template. Check the 86 px version at actual size
and on light and dark backgrounds after changing the artwork.

To regenerate all four launcher sizes (86, 108, 128, and 172 px), the 512 px
branding image, the SVG copies, and the wordmark, run from the repository root
with Python 3, Inkscape 1.x and DejaVu Sans installed:

```sh
python3 render_app_icons.py
python3 verify_source.py source
```

The script also refreshes the affected asset checksums in the integration and
source manifests. The wordmark embeds the master artwork. No renderer is needed
on the phone or during the RPM build; the exported PNGs are committed.
After changing assets, refresh the [provenance inventory](../provenance.md#recheck)
against the pinned native port before publication.

The revised artwork is included in RPM 0.5.4-3. Earlier packages retain their
original icons.

## Attribution and terms

Background geometry is adapted from Jolla's **Sailfish Apps icon template**,
available from the guidance page, under
[Creative Commons Attribution 3.0 Unported](https://creativecommons.org/licenses/by/3.0/).
Changes: teal colour, AtlasFish foreground symbol, inset editor guide, and
wordmark composition. Jolla's template readme waives attribution; this credit is
retained for downstream users. The template geometry retains its CC BY 3.0
terms. AtlasFish's foreground artwork and rendering script use the repository's
[Apache 2.0 licence](../../LICENSE). Jolla and Sailfish are their owners' trademarks.
