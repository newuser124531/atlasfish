# Route planning and guidance

Newuser Atlas combines offline map routing with online and regional offline public
transport options. Choose a mode that matches the journey and available data.

See the [illustrated guide](user-guide.md#plan-a-route) for route-mode controls,
journey cards and public transport settings in the app.

## Request directions

Select a place on the map, in search results, or in saved places, then choose a
direction action. Directions use these defaults:

| Action | Origin | Destination | Next step |
|---|---|---|---|
| To a place | Current position, when available | Selected place | Choose an origin if location is unavailable |
| From a place | Selected place | Empty | The destination picker opens immediately |

New direction requests replace the previous journey. A missing position leaves
the origin empty rather than using the map centre. When a fix arrives, an
untouched automatic origin can be filled. A manually selected origin is retained.

## Change an endpoint

Tap an endpoint in the planning header to choose another place through search,
the map or your current position. Changing one endpoint preserves the other.

During native guidance, expand the navigation menu to access endpoint editing.
During public transport guidance, expand the guidance sheet. The existing journey
continues while the picker is open. Selecting a replacement returns to route
planning; cancelling leaves the journey unchanged.

Choose **Swap origin and destination** in the planning header to reverse the
journey. The same action is available in expanded native and public transport
guidance. Swapping stops the current guidance and returns to planning. Native
routes reverse the intermediate stops as well; online transit requests fresh
options for the reversed journey. Both endpoints must be set, and the control
is unavailable while a native route is being calculated.

Saved-place labels are available in endpoint search. See [search and saved
places](search.md) for matching and filters. See the [illustrated Add Stop steps](user-guide.md#add-a-stop). Intermediate stops can also be
added, removed, or reordered through route-point controls. The ruler uses
explicitly selected points for measurement.

## Choose a route

Compare the available routes, then select the one you want. Alternative routes
come from actual calculations; some journeys have one result. Route-specific
preferences apply to that journey, while saved defaults are managed in Settings.

Offline driving, walking, and cycling use downloaded map data. Online public
transport uses the selected service. Regional offline results depend on installed
timetable or network packs; network estimates are labelled and do not contain a
live departure schedule.

### Online public transport

Choose **Transit**, then use the journey time control to select when to travel.
For **Depart at** or **Arrive by**, set the date and time before choosing
**Find journeys**. Open **Route options** to review transport preferences,
transfers, walking, and accessibility choices. Service coverage determines which
preferences can be honoured.

Expand **Service options** to see the active service and its settings. The
**Use HERE** / **Use Transitous** button changes the service for the request;
the default is managed under **Settings → Transport services**. HERE requires
your own configured credentials.

Journey cards show the total duration, departure/arrival times, walking and
transport legs. Expand the sheet to compare alternatives, select a card, and use
**Details** to inspect the itinerary before **Start journey**. Displayed times
are examples of the selected query, not a guarantee of current service.

### Departures at a place

Open a place card and choose **Departures**. Use **Map Point** to keep the board
centred on the selected place, or **Near me** to use a usable device position.
**Refresh now** requests a new snapshot. **Later +30 min** moves the query
forward; it does not enable automatic refreshing.

Read each row's status: **Scheduled** is timetable information, **Live at fetch**
is a fetched prediction, and **Old prediction** is stale live information.
Countdowns change with time even when the underlying snapshot has not refreshed.
Hold a departure to save its stop. Online boards need connectivity; offline
departures need a compatible installed timetable pack.

## Follow the journey

Start guidance after reviewing the selected route. Navigation from the current
position may require replanning when the chosen origin is elsewhere.

The compact journey sheet keeps progress and the current leg visible. Expand it
for details and secondary actions. Public transport replacements are proposals:
review the connection before accepting one. Route estimates, accessibility data
and live service information can differ from conditions on the ground.

See [voice guidance](voices.md), [language settings](localisation.md) and
[known issues](../KNOWN_ISSUES.md) for related controls and limitations.

## Share a journey

Use the share icon in the route or journey sheet. **Share…** opens the system
share interface; **Copy text** and **Copy link** place the selected journey
information on the clipboard. Review endpoints and labels before sending them.
Links can disclose exact locations, including saved Home or Work points.
