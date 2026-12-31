# Testing

## Search filters

- In portrait, select Restaurant. Verify the active category and the single row of List, Open at… and Rating. Switch categories and clear the query. The highlight should follow the query.
- Open the hours picker with no filter. Check that Open now is selected. Cancel and verify that results are unchanged. Reopen, accept, and set Rating to 4+.
- Check the list glyph, clock, and star in light and dark ambiences. Verify the list glyph also appears on **Reviews** when a reviewable place has no loaded reviews.
- Tap List beside the list icon. Check that the first pill shows a pin and reads Map and that the query and both filters are unchanged. Choose a specific date and time. Return with Map and verify the time label and rating. Expand the map results panel separately.
- Clear hours with Any time and Done. Verify that 4+ stays active. Clear the rating and check that saved labels are available again.
- Repeat with a large font and a longer translation. If the row overflows, scroll to the last pill, rotate to landscape, and check that all controls remain reachable in both views.

Run `python3 tests/test_mangrove.py` for the view switching and theme URL
checks. Confirm actual glyph rendering on Sailfish OS.

## Native reviews

On a Jolla, sign in under **OpenStreetMap account** and verify map editing and
Mangrove in the same session. Restart Newuser Atlas and verify that the linked
review session restores after unlocking OpenStreetMap, if needed. Link a
MapComplete history from the account page, refresh **My reviews**, and verify
that it stays linked after a restart. Tap a review's map icon and verify that
the named feature opens. Repeat the sign-in across a short network switch, and
confirm that a cancelled attempt cannot resume from an old browser return.
Record the visible status without collecting the return URL.

Run `python3 tests/test_mangrove.py`, `python3 tests/test_saved_search.py` and `python3 tests/test_locales.py` in the configured Qt development environment. The numeric reader fixture checks multi-byte string references, unrounded thresholds, reuse across repeated reads, and isolation between maps. The search fixture checks immediate filtering, stale callbacks, updated scores, and cache clearing. The reviews test compiles the actual store and controller with simulated secret, browser, signer, and review services. It does not write to a public dataset. The [Jolla checklist](docs/mangrove.md#jolla-acceptance-checklist) covers UI, privacy, browser return, and cross-device checks.

## Typography

- Compare menus, map and full-screen search, settings, place details, and guidance at the default and increased Sailfish font sizes. Check action labels with long translations at both sizes.
- Check that the swap controls in route planning, driving, and transit all show **↔** and are announced as **Swap origin and destination**.

## Driving layout and Sailfish cover

- Start guidance and check that Route overview, Stop, mute, and recenter are reachable. Expand the panel to check settings, voice, recording, both endpoints, and swapping. Verify the turn card takes no space while it has no instruction to show.
- Show a system overlay during guidance, then dismiss it. Next, deliberately open the Sailfish cover and return to Newuser Atlas. Confirm that guidance continues and that the map is live on return. Leave the route overview open past the normal screen blanking timeout.
- Test the guidance panel and map search shortcuts in portrait and landscape, including long translations, optional zoom buttons, and keyboard activation of the map buttons.

## Navigation audio and Media

- Start a track in Sailfish Media and preview an installed voice in **Settings → Voice and audio**. Check that the prompt is audible, the interruption ends with the prompt, and the track continues from the same position.
- While parked or as a passenger, repeat during guidance and mute midway through a prompt. Check that Media resumes and that the next prompt plays after unmuting. Repeat with a Bluetooth audio connection.
- Check that a call can still take priority. After the call, the next prompt should play with the same selected voice.

## Route controls

- Expand a driving route with both endpoints set. Check the **Origin ↔ Destination** control, the gear, and the distance shown for each alternative. Open the gear and use the pull-down to verify the ruler with the same endpoints.

## Search selection, compact layouts and guidance audio

- Search a category with many nearby pins. Pick a result from the list on the map and again from full-screen search. The outline should mark that particular place. Pan, zoom, and tilt the map, then select another place or close the sheet. Repeat for a saved label and a postcode.
- Open Home & Work. Check all four travel shortcuts for each saved location and use the edit menu to change an address, choose current location, choose on the map, and clear a saved place. If you enter from a selected place, check that the menu also offers saving it.
- Test light and dark Ambiences on route alternatives, route overview, About, and account setup. Repeat in landscape and confirm that all route-editing, attribution, and account actions remain reachable.
- While parked or as a passenger, start road guidance and a transit journey. Toggle the speaker beside the location arrow on and off and confirm that muting stops speech. Expand transit details until the map controls are covered and check the speaker in the sheet header. With no voice installed, check that the speaker opens voice settings.

## Ambience, route selection and map search

- Switch between light and dark Ambiences. Check the map toolbar, place sheet, route choices, journey timeline, voice settings, favourites, and language picker. Confirm that labels and map buttons remain legible on both map styles.
- Finish a Transit plan and close it. Open a different destination, set the endpoints, and confirm that no route or transit request starts until you tap a mode. Repeat with the same mode as the previous trip, with the Home and Work shortcuts, and with an active driving route restored after reopening.
- Search by text and by a map category. Check that the compact result list scrolls, collapses, and reopens without clearing the pins. Tap a result, close its details, and check that the map list returns. Repeat with saved labels, an opening-hours filter, a search suggestion, and landscape orientation.

## Driving guidance on Sailfish OS

- Start Newuser Atlas outdoors with other map apps closed. Go to **Settings → About Newuser Atlas → Diagnostics → GPS receiver**. Check status and the satellite counts where provided. The first-fix time must stay blank for a replay of an old GPS position or any network estimate, including one with high reported accuracy.
- Repeat on the same phone after a full app close. Compare trials in alternating order and record the time and accuracy of fresh satellite fixes separately from the time to the first visible map marker. A prior app may leave the receiver warm.

- Close Newuser Atlas completely and reopen it with location enabled. Pan the map and open Settings immediately, then repeat when system location is temporarily unavailable. The map and settings should respond while Newuser Atlas waits for a fix.
- With a 241 m estimate aged 48–70 seconds and no live fix, select a destination and a mode from **My position**. Tap **Start journey**. Check for the route, planned manoeuvres, **Route overview**, and **Stop** immediately. Check portrait and landscape in Drive, Walk, and Cycle. The speed and arrival clock should be blank or show a dash.
- With voice enabled, check that the first direction plays once as a preview. Use Back, Repeat, and Next in the banner, then select an instruction in **Route overview**. Mute and repeat. Check that the selected step stays independent of route progress.
- Replay the same timestamp for five minutes. Confirm no automatic step changes, repeated announcements, or track points. A new journey must wait once that estimate expires. Repeat with a 351 m estimate and with permission revoked.
- Supply a fresh 9 m position. Check that guidance switches on automatically with the chosen route options and stops. Repeat with loss of precision during the rebuild, with **Stop** during the rebuild, and with the app in the background. A cancelled journey must stay closed.
- During live guidance allow the fix to expire. Confirm the last confirmed step stays visible, voice pauses, then a new precise observation restarts live updates.
- Begin a route before a position arrives. Verify that **Try again** refreshes the request and **Choose on map** accepts a fixed origin. A missing fix alone must never trigger the message about enabling location services.
- With fresh readings of 241 m uncertainty, verify the approximate distance updates on an unambiguous stretch. Pass a turn and check for the next instruction once two readings show forward movement beyond the uncertainty area. Repeat at a junction, near a return leg, and with stationary data. Ambiguous readings must hold the current instruction. Confirm that no automatic arrival, reroute or track point is generated. The first precise reading should rebuild once and enable normal guidance without another tap.
- Set a short driving route with several manoeuvres. Open **Route overview** before starting and again during guidance. Check the ordered instructions, roundabout exits, next-turn highlight, and **Show on map**.
- While parked or as a passenger, check street names and exit numbers in both light and dark themes. During guidance, leave the phone untouched past its usual blanking timeout, then go to Home and return. Check that guidance continues.
- Start driving guidance, close Newuser Atlas from the app overview, and reopen it. Leave the location button untouched. Check that a live location appears and guidance to the saved destination resumes. Repeat outdoors after reopening with poor reception and waiting for the fix to return.
- While parked outdoors, start guidance and switch off location in the Sailfish settings. Check that the live speed and turn instructions give way to a location status. Switch location on and return to Newuser Atlas. Check that the position and guidance resume for the same destination.
- Restart the app with location enabled and open the map without starting a route. Check that the position arrives without pressing the location button. Start a track recording, go to Home, and check that recording continues once a live position is available.
- On Sailfish OS 5.2.0.23, open Newuser Atlas with a recent position and poor GNSS reception. Open the map after an estimate has been cached for more than 30 seconds. Tap **My position** and check for a last known position dot without an accuracy caption. Check that a fresh city-level estimate appears if no better cached position is available. Move outdoors and check that a measured fix replaces the preview without restarting the app.
- With a fresh install and no voice packs, check that a driving route starts and shows turn instructions. Open **Settings → Voice and audio**, download and preview English Cori, then select another installed road voice. Check that fallback to English requires Cori to be installed and that mute suppresses prompts.
- Outdoors with a clear view of the sky, time from starting Newuser Atlas to the first live fix during a saved journey. Repeat on the same phone and in the same spot after closing the other map apps. Count a fix only once turn instructions resume with a fresh position accurate to 100 m or better. Repeat after a brief loss of reception and check that guidance resumes without reopening the app.
- Tap **My position** twice while the location indicator is searching. Check that the request stays active and that the map centres on a usable fix. Repeat after temporarily disabling system location and reopening the app with location re-enabled.
- Start guidance or recording, go to the Sailfish cover, then reopen the app. Check that fixes continue during the activity. In idle map browsing, switch away for 15 seconds and check that acquisition continues when you return. Leave the app in the background for over a minute and check that its idle request stops.
- Switch between light and dark Ambiences with different highlight colours. Check map controls, street names, the next turn, arrival time, and Settings in portrait and landscape.
- On an upgrade from separate folders, select a common folder in **Settings → Storage** and restart. In airplane mode, open a downloaded map, play a downloaded voice, and open an offline timetable. Move the same files to microSD and back to phone storage. With the card removed, check that a move is refused and restart with the card reinserted to recover access.

Location has a single controller in `MapItem`. The combined Qt source and Sailfish
GNSS run on separate workers and deliver fixes to the map while their session
is active. The application starts both before constructing the map framework. The first
map adopts the running service. The launch request expires if the map has
not taken it into use within 30 seconds. The first-fix counter measures
elapsed time from the direct request to a new Hybris sample of 100 m or
better using a monotonic timer. GeoClue timestamps have whole-second
precision. A sample stamped in the same second as startup may be a cached
reading, so the counter waits for a later timestamp. This conservative
measurement does not delay delivery to the map. The counter resets on a
new receiver session. A dash means no qualifying direct fix was observed.
The Qt fallback may still supply positions.
`location_policy.hpp` defines the limits for accepting fixes. Map browsing
requests a lower update frequency after acquiring a fix. Guidance, recovery and
recording request one-second updates where supported. The GNSS subscription stays
open across combined source reconnects. An ordinary retry asks the existing
Qt sources for updates. Only a closed, denied, or unsupported combined source
is replaced. A pending Qt startup completes before another start can be queued. The launch request also asks Qt for satellite
updates alongside the combined provider. When the native provider is
silent, check its state and renew the request only for a reported error or
unavailable state. An acquiring or available receiver keeps its reference. The native source requests one-second updates
and checks for missed signals after 2.5 seconds and then every 10 seconds
during a stall. The private D-Bus fixture runs in builders with a session
daemon and can be run separately with `python3 tests/test_gnss_source.py`. For display, the map can show a
local last known position up to five minutes old, or a fresh coarse estimate
with up to 10 km reported uncertainty. **My position** can centre on the preview.
The map can follow a local position within 350 m for up to 30 seconds.
During a route this limit is 20 seconds. A cached estimate within 350 m
and less than five minutes old can also start a journey with planned steps.
Approximate updates require fresh observations with reported accuracy of
350 m or better and an unambiguous part of the planned route. Run
`python3 tests/test_area_guidance.py` for the network and voice scenarios.
Native route matching, arrival, and recording need a reading less than
20 seconds old with reported accuracy of 100 m or better. Planning can
also use a position within 1.5 km up to five minutes old. Expiry and provider recovery use separate timers
so a provider supplying only coarse fixes cannot keep old guidance active.

Record the application version, package checksum, device, Sailfish OS version,
map/data versions and tested scenarios. Use synthetic journeys and account data
where possible, and run navigation tests while stationary, as a passenger, or with
an appropriate replay setup.

Record guidance, live service behaviour, and offline test results separately from screenshots.

## Local checks

Run checks from the repository root:

```bash
for test in tests/test_*.py; do
  case "$test" in *test_expat_security_pin.py) continue;; esac
  python3 "$test"
done
node tests/test_endpoint_picker.js
python3 tests/test_expat_security_pin.py /path/to/upstream-expat-checkout
```

The fixtures require Python 3, a C/C++ compiler, CMake, Ninja, Git, and pkg-config.
Saved-search checks require Qt 5 Core/Gui development files. QML parsing uses
PyQt5 and reports unavailable Sailfish imports separately from syntax failures.
Run native imports and device behaviour in the Sailfish SDK and on the phone.

Coverage includes routing defaults, endpoint editing and swapping, saved-label
ranking, HTTP identity, dependency pins and rollback, Expat build compatibility,
voice-runtime CLI handling, privacy scanning, and release evidence.
`test_voice_pack_extract.py` compiles the production extractor against libarchive,
checks upstream filenames and retained notices, and rejects traversal, links,
duplicates and missing model data. Pass `--archive /path/to/Portuguese.tar.bz2`
to test the actual publisher pack. Native builds also run
`ci/check-voice-install.py` against the staged installer and speech runtime with
real Portuguese, Spanish, Japanese, and Korean downloads and synthesis.
`test_package_permissions.py` stages files under `umask 077`, detects unreadable
installed directories and notices, and verifies permission repair without changes
to file bytes, executable modes, or external link targets.

Local fixtures complement the native build. QML parsing outside the SDK does not
validate Sailfish imports or the live user interface.

## Device regression checklist

| Area | Check |
|---|---|
| Installation | Update over an existing package; verify data, launch, permissions, and rollback package |
| Maps and search | Render downloaded maps; search addresses and places; test download, pause, resume, and low storage |
| Map updates | Check and update manually with automatic updates off. Opt in with an outdated region on Wi-Fi and confirm it updates while Newuser Atlas is in the foreground. Repeat with mobile data, a route open, and low storage. Verify the preference survives restart. |
| Direction requests | To X defaults to current position or asks for an origin; From X immediately asks for a destination |
| Endpoint editing | Edit both endpoints during planning, native guidance, and transport guidance; cancel and confirm search/map choices |
| Endpoint swapping | Swap during planning and both kinds of guidance; verify stops, current-position destinations, incomplete routes, and fresh online results |
| Saved-label search | Exact Work North first; case/accents/partial words; toggle off/on and restart; rename/delete/import; hidden lists; endpoint selection and hours filters |
| Bookmark save | Open a place from an active search and save, remove, and restore it. Check the results refresh and the saved place persists after reopening the app. Repeat from a map tap. |
| Location | Test absent, late, stale, and inaccurate fixes; preserve manual point choices |
| Routes | Check each mode, genuine alternatives, selection, stops, reverse, and restore |
| Public transport | Test provider selection, refresh, offline data, boarding/alighting, missed connections, and accepted/declined replacements |
| Voice | Preview and play guidance; check mute, volume, Bluetooth, screen lock, and same-language fallback |
| Language and layout | Check representative scripts, right-to-left text, plural forms, text fit, rotation, and screen cutouts |
| Accounts | Exercise sign-in, locked/unavailable Secrets, sign-out, restart, and key persistence |
| Data and sharing | Import/export synthetic bookmarks and tracks; verify backups and system sharing |
| Interruptions | Lock/unlock, background/resume, network loss, and process restart |

## Voice installation

Test one compatible pack through download, cancellation, preparation, selection,
restart and offline playback. Exercise a missing checksum, damaged archive, wrong
hash, insufficient storage, and unsupported model family. Failed preparation must
leave an existing working pack intact. Verify models that share files are removed
consistently.

Inspect `voice-runtime-help.txt` for actual program output and exit status. This
checks the CLI; speech synthesis and playback require a real preview or journey.

## Release evidence

The build checks exact source content, native dependency linkage/API behaviour,
locale consistency, staged files, and the final RPM. Review the generated reports
and unresolved findings before publication. See [release evidence](docs/audit-workflow.md)
and [release validation](docs/production-validation.md).

Measure performance using the [battery testing procedure](docs/battery-testing.md)
with comparable baseline conditions. Record failures as well as successful cases.

## Indoor positioning in 0.5.4-30

1. Close Newuser Atlas, keep Wi-Fi enabled, then launch it and tap My position.
   Open Settings → About Newuser Atlas → Diagnostics. Record the first fresh fix, last source,
   radius, age, count, and longest gap after 90 seconds. Note the street
   relative to a known map point. A small reported radius can still be wrong.
2. In Map and display toggle Online positioning off, then on. Compare
   Sailfish alone, automatic beaconDB, and automatic beaconDB with HERE.
   Restart for a new session each time. HERE needs its Network Positioning
   service enabled for the key saved under Transport services. Watch the
   request count and any service error. A rejected or unavailable service
   must leave native positioning running.
3. Disable extra lookups during a request. No late response should be used.
   Check background guidance and return to the map. Stop navigation and
   minimise the app. Extra lookups should stop. Confirm disabling phone
   location prevents new requests. A repeated 241 m sample must never count
   as a precise update. Check that real turns advance only on a moving test.
4. For a simultaneous comparison, leave HERE WeGo guiding. On the Mac run
   `python3 "$(cat "$HOME/Developer/.atlasfish-0.5.4-30-workspace")/kit/compare-indoor.py"`.
   Enter the Jolla SSH address. In Newuser Atlas tap My position, open
   Settings → About Newuser Atlas → Diagnostics and choose Start comparison. Enter the developer
   password for read-only AppSupport snapshots. Leave Newuser Atlas in front.
   The report is printed and saved in Downloads on the phone. The session
   ends automatically or when stopped in Settings.
5. The comparison pairs fresh measurements within two seconds. A missing
   per-app coordinate is explicitly reported. Delivery counts and Android
   last-location snapshots cannot establish the position HERE used internally.
   Agreement between two apps cannot establish absolute location accuracy.


## Settings and HERE key upgrades

- Open About Newuser Atlas from Settings and from Help. Test logging and log size,
  GPS status, local comparison, and the independent online provider statuses.
- Replace an existing HERE key without using Forget. Restart and check the
  new key loads. Cancel a replacement and verify the working key is retained.
  Turn HERE off and confirm that beaconDB can still return a fix. Forget
  the key, restart, and verify that HERE stays inactive.
- Check Map and display → OpenStreetMap profile and the account shortcut.
  Open Offline maps, check updates, and open scheduled departures from a
  downloaded journey with a timetable installed.
