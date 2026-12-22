# AtlasFish illustrated user guide

AtlasFish combines offline maps, place search, route planning and public
transport in a map-first Sailfish OS interface. This guide follows the supplied
English-language screenshots. Labels can vary with language and app version.

Images show captured UI states, not current service information or additional
device-test results. Solid dark boxes hide private saved-place details,
coordinates and location-relative distances.
Public landmarks and map labels remain visible. See the
[full gallery](screenshots/README.md) and [screenshot privacy guide](sharing-screenshots.md).

## Start with the map

Tap **Where to?** to search, or choose a category such as **Restaurant**, **Café**
or **Supermarket**. The lower map controls open Home/Work shortcuts, favourites,
sharing and the menu. The layers button opens map appearance controls; the
position arrow requests the current location.

Map appearance has **Walking**, **Cycling**, **Driving** and **Public transport**
presets, plus controls such as transit lines, contours and 3D buildings. A map
appearance preset changes the presentation; use the route-mode strip to choose
how to travel.

| Map browsing | Public transport map appearance |
|---|---|
| <img src="screenshots/34-light-map.png" alt="Map search bar, categories and lower controls" width="260"> | <img src="screenshots/12-map-appearance-transit.png" alt="Public transport map preset with transit line control" width="260"> |

Light and dark map examples are in the [gallery](screenshots/README.md#maps-and-place-cards).
Use **Settings → Map and display** for appearance, measurement units, map-label
size and other map preferences.

## Download maps

Open **Settings → Offline maps**, search for a region and download the areas you
need. Country rows can contain several maps; the displayed map count helps
distinguish a partial country download from a complete one. Allow storage for
updates as well as the installed maps.

<img src="screenshots/32-offline-maps.png" alt="Download Maps page with country map counts and stored sizes" width="260">

To update manually, pull down on **Offline maps** and choose **Check for
updates**. When updates are available, choose **Update all** or use a region's
**Update map** action. AtlasFish uses the map series supported by its navigation
engine.

Enable **Automatically update maps** on the same page to check daily and start
updates for downloaded regions when AtlasFish is open on Wi-Fi and no journey
is active. The option is off by default. Download progress and cancellation are
available in **Offline maps**.

Downloaded maps support local browsing, map search and native road routes.
The same downloads include available native transport coverage. Separate
timetables still supply scheduled departures where installed. Online journey planning and fresh service predictions still
need their respective service and a connection. See [known issues](../KNOWN_ISSUES.md).

## Search and opening hours

Enter a place or select a category. Tap **List** beside the bulleted list
icon to see full-screen results. Tap **Map** beside the pin to return with
the same filters. Tap a result to open its place card. For longer labels,
scroll the row of pills sideways.

By default, places can appear regardless of their hours. Tap **Open at…** and
confirm **Open now** with **Done**, or select **Open at a specific time** and
set the local date and time. Tap the active time to change it. **Any time**
followed by **Done** clears the filter. **Cancel** keeps the previous choice.
Recorded hours can be incomplete or outdated.

The screenshots below show the earlier layout. Updated search images are pending.

| Search list | Choose a time | Filtered results |
|---|---|---|
| <img src="screenshots/22-search-results.png" alt="Restaurant results with location distances covered" width="210"> | <img src="screenshots/23-opening-hours-filter.png" alt="Opening hours dialog with a specific date and time" width="210"> | <img src="screenshots/24-search-at-selected-time.png" alt="Places recorded as open at the selected time; distances covered" width="210"> |

**Search saved labels** also searches your favourite-place labels. These results
are excluded while an opening-hours filter is active because saved labels have
no verified opening hours. See [search and saved places](search.md) for matching,
priority and hidden lists.

## Find and write reviews

Tap the **Rating** pill beside the hours filter and choose **2+**, **3+**, **4+** or **5**. Choose **Any rating** to clear it. A result shown as **4.6 ★ (37)** has 37 reviews. A rounded 4.0 can fall below the 4+ threshold. Saved labels have no verified ratings and reappear when rating and hours filters are cleared.

Tap the rating on a place card to read reviews, newest first. **Copy text** copies the opinion. **Write a review** opens the editor even when no one has reviewed the place yet. Choose a star rating to publish. The written review and public name are optional. Leave the name blank if you do not want one shown. Published reviews are reusable by other apps.

**Settings → Reviews** has two choices.

- **Automatic** is the default unless a choice is already saved. You see local reviews first. When connected, AtlasFish checks Mangrove for the selected public place if its reviews are missing or at least 15 minutes old. The service receives the place name and map coordinates. If you lose connectivity, you can keep reading and writing drafts. An open place can refresh when you reconnect.
- **Offline only** always uses downloaded reviews and any complete snapshots already on the phone. It makes no review requests.

On the reviews page, **Live** means the current place just received a successful update, **Cached** means the last saved Mangrove snapshot and **Offline map** means reviews included with the map. Use **Refresh** for a new check. Use **About AtlasFish → Diagnostics → Clear review cache** to return to downloaded reviews and keep your drafts.

Open **Settings → My reviews → Drafts** to edit, locate or delete a draft. Cancel keeps changes as a draft. Reconnecting and signing in never publish a draft.

To contribute, enable **Automatic** and open **Settings → My reviews → Sign in with OpenStreetMap**.

- **Connect Mangrove reviews** signs you in for map edits and reviews. Confirm your OpenStreetMap account in the browser. If you already edit maps, confirm that same account once to link it. Pending map edits may upload.
- **Sign in separately** connects reviews through Mangrove without changing the map account. You can use this option if shared login is unavailable.

After a restart, use **Unlock reviews**. If asked, unlock your OpenStreetMap profile first. Signing out of reviews keeps the map account. Signing out of the map account disconnects linked reviews. A separate review login stays independent.

Check the account and text before tapping **Publish review**. An existing contribution opens for editing. Under **Published**, refresh to see contributions from the same reviewer identity on other devices. Deleting a review requires confirmation. Only the account associated with a draft can publish it. See [review sign-in](mangrove.md) for details.

## Read a place card

Tap a place to see its available details: category, address, opening hours,
description, website and other links. **Route from**, **Save** and **Route to**
are at the bottom. Additional actions can appear further down the card,
including **Departures** and editing links. External links open the relevant
service or application.

| Landmark card | Opening-hours example |
|---|---|
| <img src="screenshots/36-landmark-card.png" alt="Nelson's Column place card with route and save actions; distance covered" width="260"> | <img src="screenshots/37-place-opening-hours.png" alt="Buckingham Palace place card showing recorded opening status; distance covered" width="260"> |

These are public map examples. Their opening status and descriptions are
captured content, not a recommendation or a statement of current conditions.

## Plan a route

Choose a place, then **Route to** or **Route from**. Directions to a place use
the current position when available; otherwise choose an origin. Directions
from a place ask for a destination. Tap **From** or **To** to change an endpoint.

Choose **Drive**, **Transit**, **Walk** or **Cycle** in the strip at the top.
Inspect the map and route summary before **Start journey**. A route between two
manually selected public landmarks is useful for planning without disclosing
your own position.

| Driving route | Cycling route |
|---|---|
| <img src="screenshots/02-driving-route.png" alt="Driving route between Buckingham Palace and Hampstead Theatre" width="260"> | <img src="screenshots/13-cycling-route.png" alt="Cycling route between the same public landmarks" width="260"> |

See [route planning](routing.md) for endpoint swapping, stops, alternatives and
editing a route during guidance. Starting guidance from somewhere other than
the planned origin may require replanning.

## Compare public transport journeys

Choose **Transit** and set the travel time. Open **Route options** to review
preferred transport types, transfers, walking and accessibility choices.
Choose **Find journeys** after setting the endpoints and time.

| Planner | Preferences | Alternatives |
|---|---|---|
| <img src="screenshots/05-transit-planner.png" alt="Public transport planner with departure time and Find journeys" width="210"> | <img src="screenshots/06-route-options.png" alt="Transport preferences and route options" width="210"> | <img src="screenshots/04-transit-alternatives.png" alt="Expanded comparison showing journey times, walking and transport legs" width="210"> |

Expand the results sheet to compare journey cards. Select a card, inspect
**Details**, then choose **Start journey**. Walking legs, transport segments,
departure/arrival times and transfers help compare the options. Times and
availability depend on the query, provider and current data.

The planner's **Service options** reveals service switching and configuration.
Set the default under **Settings → Transport services**; HERE needs your own
credentials. **Live journey updates** is controlled there too. See
[routing](routing.md#online-public-transport) for provider and offline limitations.

## Check departures

Open **Departures** from a place card. **Map Point** uses the selected map
location; **Near me** uses a usable current position. **Refresh now** requests
a new snapshot and **Later +30 min** moves the query forward.

<img src="screenshots/16-departures.png" alt="Departures at a selected public map point, with Scheduled status" width="260">

Read the status on each row. The shown examples are **Scheduled** timetable
entries. A moving countdown alone does not mean a prediction has refreshed.
See [departure status and snapshots](routing.md#departures-at-a-place).

## Save places and share journeys

Use **Save** on a place card for favourite lists. Open **Settings → Saved places**
or the map's favourites button to browse them. The pull-down menu includes list
creation, import, export and visibility controls.

Set private shortcuts in **Settings → Home & Work** using address search, current
location or a chosen map point. The mode buttons request directions to the saved
point. **Clear saved place** asks for confirmation before removing a shortcut.

| Home & Work | Favourite lists | Journey sharing |
|---|---|---|
| <img src="screenshots/18-home-work.png" alt="Home and Work controls with both private saved-place values covered" width="210"> | <img src="screenshots/20-favourites-menu.png" alt="Favourites pull-down menu with import, export and list controls" width="210"> | <img src="screenshots/10-share-journey.png" alt="Journey share panel with Share, Copy text and Copy link" width="210"> |

The journey sheet's share icon opens **Share…**, **Copy text** and **Copy link**.
Review the payload before sending it. A link or favourites export can contain
exact coordinates even when a screenshot of it has been redacted.

## Voices and language

Open **Settings → Voice and audio** to manage guidance and compatible voice
packs. The installed section shows the selected voice with a check mark;
available packs show download controls. **Voice Instructions** controls spoken
guidance. Download and preview a voice before relying on it offline.

Open **Settings → Language** for the interface language, or choose **Follow
system**. The language page asks for an application restart. Voice language is
managed independently in **Voice and audio**.

| Voice packs | Interface language |
|---|---|
| <img src="screenshots/28-voice-audio.png" alt="Voice instructions switch and installed and available voices" width="260"> | <img src="screenshots/29-interface-language.png" alt="Interface language selector and restart instruction" width="260"> |

See [voice guidance](voices.md) for compatibility, downloads and road-instruction
language support, and [localisation](localisation.md) for the different language
settings.

## Positioning and diagnostics

Sailfish positioning stays active while AtlasFish needs a location. When
online positioning is allowed and satellite accuracy is poor, a shared Wi-Fi
and LTE scan goes to beaconDB and, with an enabled and unlocked key, HERE.
This can use mobile data and incur HERE charges. Turn off **Online positioning**
in **Map and display** to use Sailfish alone. The app preserves a previous
explicit Sailfish-only choice.

Use **Transport services → HERE credentials** to unlock, replace or remove
a key. Replacing a key saves the new record in Sailfish Secrets before
retiring the old one. HERE positioning is independent of the selected
journey planner and requires Network Positioning access.

Open **About AtlasFish → Diagnostics** for logging, GPS receiver state,
satellite counts, the accepted location source, first fix, update gaps,
online service status, the local comparison and review cache controls.

## Find a setting

| Setting | Use |
|---|---|
| Default route options | Save transport preferences for future requests |
| Voice and audio | Enable speech and manage voice language and packs |
| Language | Select the interface language |
| Map and display | Appearance, units, map labels and general preferences |
| Transport services | Choose the online service and live journey updates |
| Offline maps | Download and update maps, including native transport coverage |
| Storage | Choose where maps, voices and offline timetables are kept |
| Home & Work / Saved places | Manage shortcuts and favourite lists |
| Saved journey | Reopen an available saved transport journey |
| Reviews | Choose Automatic or Offline only for selected places |
| My reviews | Manage drafts, sign in and manage published reviews |
| OpenStreetMap account | Configure the optional map-contribution account |
| About AtlasFish | Application information, notices and Diagnostics |
| About AtlasFish → Diagnostics → Clear review cache | Remove saved review snapshots while retaining drafts and map files |

The [settings screenshots](screenshots/README.md#settings-and-downloads) show the
menu in full. For installation and updates, see [installation](../INSTALL.md).
