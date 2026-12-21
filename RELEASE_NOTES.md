# AtlasFish 0.5.4-19

Menus, map controls, buttons, search results and guidance use a shared typography
scale based on Sailfish's text sizes.

The driving panel shows speed, time, arrival and distance in less space, with
Route overview and Stop always available during a drive. Empty turn cards
collapse, and search shortcuts wrap on narrow screens.

Guidance stays awake while the route overview is open or the app is in the
cover view. Temporary loss of focus keeps the visible map rendering.
The voice player now builds with the C++ standard supported by Sailfish's
Qt 5.6 resource policy headers.

Installed-voice prompts now request Sailfish navigation audio focus so Media can
yield during instructions and resume when they finish.

The swap control reads **Origin ↔ Destination**. The driving route sheet uses
the gear for route options. The ruler is in the route options pull-down menu.

Selecting a search result outlines its location on the map. A speaker control
beside the location arrow toggles voice during driving, walking, cycling and
transit guidance. If the transit sheet covers the map controls, use the speaker
in its header.

Home and Work each have four small route shortcuts and an edit menu with the
address, current location, map picker and clear actions. Route sheets, navigation,
About and account pages use more compact controls and Ambience colours.

Pages let the Sailfish Ambience show through. Map controls, journey sheets and
pickers use Ambience colours and Silica action icons.

Choose Drive, Transit, Walk or Cycle before AtlasFish calculates a new route.
Search results on the map appear in a scrollable list above the toolbar. Tap
the list header to collapse it while leaving the pins visible.

Location startup and satellite requests run outside the interface thread.
The map stays interactive while Sailfish's location service is slow to respond.

Tapping **My position** while AtlasFish is searching keeps the request active.
AtlasFish asks for satellite positioning when the system's first provider supplies
no usable fix. If a recent approximate position is available, the button can centre
the map on it while the app continues looking for a measured fix.

AtlasFish uses one device location subscription for browsing, planning and guidance.
It requires recent measured fixes for guidance and recording, keeps monitoring while
guiding in the background, and reconnects when the provider stops delivering usable fixes.

Settings and Storage use native Silica controls. The map controls and navigation
overlays take their colours from the active Ambience and keep route information legible.

English Cori is now a separate download in **Settings → Voice and audio**.
Visual guidance works immediately. Download English or another road voice to
enable offline speech, or use a compatible installed system voice.

In **Settings → Storage**, choose phone storage, a
folder on the phone, or a mounted memory card. AtlasFish moves maps, voice packs
and offline transport together on restart and keeps the originals if a copy fails.

AtlasFish reconnects if the system location provider stops delivering fresh fixes.
Live guidance uses a recent fix with measured accuracy. Approximate fixes can
help with trip planning, and guidance displays **Waiting for location** when its
position expires. Recent drives can resume after reopening AtlasFish.

Driving guidance keeps its screen-on request active.
Street names and exit numbers have higher contrast. **Route overview** shows the
turns, distances and roundabout exits before departure and during driving guidance.

Voice guidance uses the selected road voice when available and can fall back to
English when Cori is installed. **Settings → Voice and audio** includes a test button.
