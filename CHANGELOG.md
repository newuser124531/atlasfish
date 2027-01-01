# Changelog

## 1.0.10

- Refresh the repository documentation and Newuser artwork.

## 1.0.9 · prerelease

- Rename AtlasFish to Newuser Atlas and show Atlas in the Sailfish launcher.
- Use the teal compass-rose artwork for the launcher, cover, and About screen.
- Keep the `harbour-atlasfish` upgrade path and existing app data.

## 1.0.8 · stable

- Store OpenStreetMap and Mangrove session settings in the writable Sailjail app configuration directory.
- Import readable account state from older builds.
- Bundle the pinned CoMaps Sailfish source and submodules in the release source ZIP.

## 1.0.7

- Keep OpenStreetMap signed out on the device even when Sailfish Secrets denies credential removal.
- Restore saved Mangrove sessions after restart and show secure-storage errors when restoration fails.
- Forward browser sign-in callbacks to the running application before initializing a second window.

## 1.0.6

- Serialize Qt positioning provider creation to prevent a startup race during plugin discovery.
- Keep both secure credential slots and allow sign-out when Sailfish Secrets protects the inactive entry.
- Reuse an empty selected slot when a protected inactive entry blocks a new OpenStreetMap or Mangrove sign-in.

## 1.0.5 prerelease

- Recover a linked Mangrove sign-in from Sailfish Secrets at startup, even if the network is still coming up or the local link settings are missing.
- Retry temporary signer failures and continue to offer to unlock the saved session while verification is pending.

## 1.0.4

- Fix a home-screen launch failure by using AtlasFish's D-Bus single-instance guard for foreground activation.

## 1.0.3

- Restore a saved Mangrove review session after restart when the link settings are missing. Restoration verifies the session against the signed-in OpenStreetMap account.

## 1.0.2 · stable

- Recover HERE key saves when the inactive Sailfish Secrets entry is inaccessible and the selected entry is empty.
- Log the D-Bus error name when the system GPS provider cannot be reached.
- Refresh the screenshot gallery, document the Harbour package switch, and publish the Harbour RPM on Harpoon's stable channel.

## 1.0.1 Harbour prerelease

- Unified review rating, voice status, and transport action icons with the Sailfish theme.
- Added a Harbour RPM variant with private voice helpers and their required libraries.
- Kept original search category artwork, route markers, and lane arrows.


## 1.0.0 · stable

- Organise the map toolbar, position controls, and layers panel into separate components.
- Store Mangrove snapshots by place so a refresh writes one snapshot and a small index. Migrate the previous review cache while preserving drafts.
- Refresh the screenshot gallery and user guide, fix release documentation, and add an SSH sampler for device measurements.

## 0.6.0-13 · stable

- Fix compilation of the named-place lookup used by My reviews.
- Use Sailfish theme icons for Drive, Transit, and common place-editor fields. Draw matching AtlasFish glyphs for walking, cycling, distance measurement, map layers, location states, and track recording.

## 0.6.0-12 · stable

- Use one OpenStreetMap sign-in for editing and Mangrove. Restore saved sessions, and keep MapComplete linking under OpenStreetMap account.
- Open named map features from My reviews. Fetch reviews online and use downloaded or cached results offline.
- Remove redundant UI descriptions and use Oxford commas in English interface text and documentation.

## 0.6.0-11 · stable

- Give My reviews single-line entries and a compact action row. Keep the published and draft controls together.
- Load published history by Mangrove identity across apps. Offer the official MapComplete linking page and keep edits tied to the original review.

## 0.6.0-10 · stable

- Save newly authorised Mangrove sessions in an alternate Sailfish Secrets entry before retiring the old one. Recover from an occupied inactive entry and show the secure storage error code when saving is refused.

## 0.6.0-9 · stable

- Compile the desktop D-Bus adapter with Sailfish’s Qt 5.6 tools. Its meta-object generation runs without the CoMaps engine headers.
- Accept browser returns through both Sailfish desktop D-Bus entry points. Keep pending review sign-in through a temporary bearer change and show waiting, verification, and timeout states.
- Publish the illustrated 0.6.0 guide, including Mangrove reviews, driving guidance, and adding stops.
- Standardise the README and document installation via Harpoon and GitHub.

## 0.6.0-8 · stable

- Release native Mangrove reviews, local rating filters, offline drafts, and optional OpenStreetMap account linking on the stable channel.
- Update the installation, user, and maintenance guides. Add Harpoon instructions, refresh known issues, and thank Sailfish OS forum testers.

## 0.6.0-7 · prerelease

- Restore the missing icons on the **List** search control and the **Reviews** shortcut using the Sailfish theme. The **Map** control retains its pin.
- Check the search and review icon names during the build. Verify RPM evidence and the uploaded assets before publishing a prerelease.

## 0.6.0-6

- Include the registered Mangrove client and offer consent-based sign-in with the OpenStreetMap editor. Keep an independent review login available.
- Verify the existing editor account before linking, protect saved sessions with Sailfish Secrets, and disconnect linked reviews on editor sign-out. Preserve drafts through cancelled, failed, and expired logins.

## 0.6.0-5

- Label the map’s results button List. The first pill in either view names the view it opens.

## 0.6.0-4

- Keep Search and Map in the first position in a single row of filters. Scroll sideways for longer labels.
- Combine the opening-hours choices under Open at… and suggest Open now when no time is set. Only Done applies a change.
- Highlight the selected category and use smaller category pills with the same touch area.

## 0.6.0-3

- Move Clear review cache to About AtlasFish → Diagnostics. Reviews and My reviews remain in Settings.

## 0.6.0-2

- Use Automatic for reviews unless you have already chosen a mode. Fall back to saved reviews without a connection and show the source on the reviews page.
- Apply rating changes to the current results immediately, then look for more matches on the search worker. Read only the numbers needed for the average, reuse them across searches, and skip unrated candidates early.
- Update affected ratings in the list and on the map when a selected place refreshes. Searching never requests reviews from the network.

## 0.6.0-1

- Read native Mangrove reviews from downloaded maps. Opt in to automatic refresh for the selected place, or clear the public cache without losing drafts.
- Show stars and counts in full-screen and map search. Combine the minimum score and opening hours before the result limit, and keep hotel classification separate.
- Compose offline, resume multiple private drafts, and open their places from My reviews. Registered builds can sign in with OpenStreetMap through the Open Reviews signer and publish, edit, or delete owned reviews.
- Add review strings for all 47 supported languages, mocked integration checks, privacy guidance and a [device test plan](docs/mangrove.md).

## 0.5.4-30

- Use one scan for beaconDB and enabled HERE positioning alongside Sailfish. Each online service handles failures and rate limits independently.
- Replace saved HERE keys without forgetting the working key first. Unlock stored keys in Transport services.
- Collect logging, GPS receiver status, location quality, and local comparison under About AtlasFish → Diagnostics.
- Remove the duplicate Offline transport shortcut. Keep offline maps, timetable data, and departure boards.
- Identify the OpenStreetMap profile in Map and display.

## 0.5.4-29

- Start a separate network-only GeoClue client alongside GNSS and combined positioning.
- Add optional beaconDB and HERE Network Positioning lookups from a completed Wi-Fi scan and serving LTE cell. Extra lookups are off by default.
- Accept delayed precise fixes over newer coarse estimates within the existing freshness limit. Use motion observations to screen brief position jumps.
- Show accepted source, reported radius, age, time to first fresh fix, and update gaps under Settings → Positioning.
- Support a two-minute, on-device diagnostic comparison with Android location data.

## 0.5.4-28

- Read the first planned direction aloud when starting with an approximate position and voice enabled.
- Use fresh network observations with up to 350 m reported uncertainty for approximate directions on unambiguous stretches of the route.
- Allow review and replay of steps while precise positioning is unavailable. Browsing leaves automatic progress unchanged.
- Keep arrival, road matching, rerouting, and recording on the precise location path.

## 0.5.4-27

- Start a journey from an estimate less than five minutes old with reported uncertainty of 350 m or better.
- Show planned manoeuvres and the route overview during acquisition for driving, cycling, and walking.
- Keep the positioning subscriptions active through retries. Preserve the original timestamp of cached readings.
- Recalculate from the first fresh, precise position and follow the route automatically with the chosen options and stops.
- Freeze progress and silence prompts on location loss. Discard delayed results when the journey is closed.

## 0.5.4-26

- Start the Sailfish GNSS and Qt requests before the map engine loads. Transfer the running session and any early fix to the map.
- Check whether a silent native receiver has actually started. Retry an inactive request and keep an acquiring receiver running.
- Show the receiver state, satellite counts when available, and time to the first fresh navigation-quality GNSS reading under Settings → About AtlasFish.

## 0.5.4-25

- Use the latest validated position directly when planning a route. Keep looking for a missing origin and provide retry and map selection controls.
- Start a journey with a fresh local reading. Show its measured uncertainty and reserve turn prompts, route matching, and track recording for more precise fixes.
- Request satellite positions alongside combined positioning when starting a route or when the native receiver is silent. Preserve responsive network subscriptions and retry stalled receivers.

## 0.5.4-24

- Use a recent neighbourhood position for route planning when a live fix is still being acquired.
- Keep the route visible after Start and begin live guidance automatically when a usable position arrives.
- Remove the text and distance from the approximate position marker.

## 0.5.4-23

- Start Sailfish location acquisition when the map opens, including when it restores with no position.
- Run the GNSS subscription independently of Qt's combined location startup, and preserve it while the combined source recovers.
- Retry a missing combined source sooner and keep map estimates visible through a failure of that source.

## 0.5.4-22

- Request Sailfish GNSS as soon as guidance or recording needs a precise position, and keep that request active while the combined location provider reconnects.
- Receive fixes directly from the native GNSS provider when available, with Qt satellite positioning as a fallback.

## 0.5.4-21

- Show a labelled last known position or coarse estimate while waiting for a measured fix on Sailfish OS.
- Keep an existing location request through short app switches and honour explicit locate requests during slow acquisition.

## 0.5.4-20

- Keep the combined Sailfish location source running while requesting a satellite fix. Keep listening when the map times out waiting for a position.
- Show fresh approximate positions on the map while waiting for a measured fix. Navigation and recording retain their accuracy requirements.

## 0.5.4-19

- Use the bidirectional arrow in the English route swap label.
- Standardize theme-scaled headings, body text, and details across menus, map controls, search, place cards, and guidance.

## 0.5.4-18

- Build the Sailfish navigation voice player with the C++ standard supported by Qt 5.6's resource policy headers.
- Keep guidance awake across the route overview and cover view. Keep the map rendering through temporary focus changes.
- Keep Route overview and Stop visible in the compact driving panel. Collapse empty turn cards and space out map buttons.

## 0.5.4-17

- Request Sailfish navigation audio focus for each installed-voice prompt, so Media can yield and resume around guidance.
- Keep the selected voice available when audio focus is temporarily denied.

## 0.5.4-16

- Shorten the route swap label, remove the duplicate driving options button, and move the ruler out of the route sheet.

## 0.5.4-15

- Outline the exact place selected from either search-results list. The outline follows the map as it moves.
- Add a speaker toggle beside the location arrow during road and transit guidance.
- Use compact Home and Work shortcuts, native edit menus, flatter route and guidance controls, and simpler About and account pages.

## 0.5.4-14

- Follow the active Ambience across pages, sheets, controls, and pickers. Use Silica icons for common actions while retaining navigation artwork.
- Wait for a travel mode on new route drafts. Keep explicit shortcuts and saved-journey recovery.
- Browse and select search results in a collapsible list over the map.

## 0.5.4-13

- Keep the map responsive while GeoClue starts, reconnects, changes positioning methods, or releases its client.
- Discard fixes and errors from an ended or replaced positioning session.

## 0.5.4-12

- Keep location active when the locate button is pressed while waiting. Request satellite positioning if the first provider delivers no usable fix.
- Accept fresh fixes within the previous 100 m guidance limit and let a better fix replace a weaker one with the same timestamp. A recent approximate position can centre the map on request while guidance waits for a measured fix.

## 0.5.4-11

- Share one device location subscription across map browsing, route planning, navigation, and track recording. Accuracy and freshness requirements follow the active task, and guidance reconnects if usable fixes stop arriving.
- Coalesce map download progress refreshes and avoid extra search work when clearing the query.
- Bring Storage to the top level of Settings. Use Silica controls for Settings and Storage and adapt navigation overlays to the active Ambience.

## 0.5.4-10

- Choose one folder for maps, voices, and offline transport. AtlasFish checks every copy before switching locations, including when upgrading from separate folders.

## 0.5.4-9

- Make the English Cori voice an optional, verified download. The speech runtime stays installed, and visual navigation works without a voice pack.
- Choose separate phone folders or microSD locations for maps, voices, and offline transport data. AtlasFish moves each selected library on restart.

## 0.5.4-8

- Reconnect to the system location provider during normal map use, navigation, and recording.
- Use fresh, measured fixes for live location and show a waiting message during guidance if the fix expires.

## 0.5.4-7

- Preserve recent driving routes during startup and reconnect to the location service if it stalls while resuming a drive.

## 0.5.4-6

- Keep the display awake during guidance and resume recent driving routes after an app restart once GPS is available.
- Improve street-name and exit-number contrast on the navigation banner.
- Use the built-in English road voice when the preferred voice cannot provide directions.
- Show driving manoeuvres in Route overview before departure and during guidance.

## 0.5.4-5

- Restore current CoMaps downloads and updates with map series `2026.10.27`.
- Add optional automatic updates for downloaded offline maps.

## 0.5.4-4

- Fix a crash when saving or removing a place while a search is active.

## Source notice correction — 13 December 2026

- Add explicit modification notices to 82 changed CoMaps/native-port files.
- Publish a file-level source provenance report and reproducible inventory check.
- Refresh source checksums and clarify which package includes the revised icon.

## 0.5.4-3

- Use the revised AtlasFish icon on the diagonal Sailfish template background.
- Update launcher exports at 86, 108, 128, and 172 px and the application wordmark.
- Include editable artwork, export instructions, and Jolla template attribution.
- Retain the verified voice installation fix from 0.5.4-2.

## 0.5.4-2

- Fix downloaded voice installation rejecting the upstream eSpeak `Mr serious` filename.
- Retain strict archive path, link, checksum, and required-file validation.
- Check real Portuguese, Spanish, Japanese, and Korean downloads and synthesis during native builds.
- Accept revision 2 in RPM identity and release review and publish verified RPM and source downloads after a successful build.

## 0.5.4

Initial public release, bringing together offline maps and navigation,
public transport planning, local speech, saved places, and editable route endpoints.

- Include five upstream Expat fixes after the 2.11.0 release.
- Preserve current-position defaults and endpoint editing during guidance.
- Swap origin and destination in planning and guidance, including fresh online transit options.
- Search saved-place labels before map results, with a remembered include/exclude switch.
- Add package-header privacy checks and neutral package metadata.
- Provide application source, pinned build inputs, notices, and release tools.
- Consolidate the native build and remove superseded update and recovery tools.
- Record Jolla Phone (2026), Sailfish OS 5.2.0.22 functional validation.

Current constraints and release validation are recorded in [known issues](KNOWN_ISSUES.md).
