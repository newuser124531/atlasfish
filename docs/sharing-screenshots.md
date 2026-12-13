# Sharing screenshots safely

Use public landmarks and manually selected endpoints when preparing examples.
The [illustrated guide](user-guide.md) demonstrates a route between public
places. A public-place name does not make the rest of an image safe to publish:
distances, bearing arrows and current-position routes can reveal where
the device was.

## Prepare the example

1. Move the map to a public landmark. Set both route endpoints explicitly and
   avoid **My Position**, **Near me** or a saved Home/Work shortcut for the example.
2. Use an empty or synthetic favourites list. Check search suggestions, selected
   results and route headers for personal labels.
3. Avoid account and credential screens. Dismiss notifications and remove
   usernames, email addresses, tokens, keys and private filenames.
4. Capture the screen needed for the report. Prefer separate, clearly readable
   screenshots over a long sequence of nearly identical states.

## Cover location clues

| Screen | Review before publishing |
|---|---|
| Home & Work / favourites | Saved addresses, coordinates, custom labels and employer names |
| Map and navigation | Current-position marker, accuracy circle, private pins, route geometry and street/house labels near private points |
| Route summary | Private endpoints and times/distances calculated from a private origin |
| Place cards and search results | Distance and bearing from the device to each public result; coordinate rows |
| Departures | Whether the board uses **Near me** or an explicitly selected public **Map Point** |
| Sharing | Coordinates inside links, copied journey text, filenames and previews |
| Settings and accounts | Profile names, email addresses, service keys and diagnostic text |

Use solid opaque boxes with margins around all sensitive text and geometry.
Blur and pixelation can leave recoverable clues. If a route reveals a private
origin, cover the route and surrounding map as well as the written address.
Check every screenshot in the set: several distances or bearings to known places
can narrow down a position when combined.

## Export and verify

Export a flattened copy without metadata or editable layers. Open that exported
copy at full resolution and inspect the edges of every box. Check the filename,
thumbnails, embedded text and accompanying archives. Keep originals outside the
repository and the publication ZIP; renaming an original does not anonymise it.

Review shared links and favourites/track exports separately. Covering their
appearance in a screenshot does not alter the underlying location data.

For a bug report, include the app version, Sailfish OS version, device, mode,
provider, downloaded data and reproduction steps. Screenshots document the
visible state; they do not prove that guidance, downloads, speech or live updates
completed successfully. See [testing](../TESTING.md).

## Scope of the example gallery

The [gallery](screenshots/README.md) contains 37 flattened PNG copies from the
supplied screenshots. It covers private saved-place values, current-position
route geometry and associated metrics, coordinate rows, location-relative
distances/bearings and a screenshot filename notification. The two
current-position examples are deliberately covered broadly; use the public
landmark routes for clearer documentation.

Other public map labels, landmark descriptions, transport queries, settings and
downloaded-region choices remain visible. Generic **Home** and **Work** control
names remain visible, while the saved values below them are covered. No private
originals or original capture filenames are included. Images preserve their
original dimensions and all pixels outside the redaction rectangles.

The [redaction manifest](screenshots/redactions.json) records final filenames,
dimensions, mask rectangles and SHA-256 checksums. Coordinates in that manifest
are image-pixel positions, not geographic coordinates. It contains no removed
text or source images.
