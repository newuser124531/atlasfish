# Interface guidelines

AtlasFish uses a map-first layout with native Sailfish interaction patterns.
Use consistent surfaces, readable contrast, and controls sized for touch. Respect
system appearance, orientation changes, and screen cutouts.

## Navigation and route sheets

Use the shared route-mode, route-choice, and sheet-handle components across modes.
The collapsed sheet shows the selected route and essential progress. Expand it
for alternatives, itinerary details, and secondary actions. Keep dragging, tapping
and scrolling predictable.

Present calculated route times and geometry consistently. Label offline network
estimates and leave unavailable durations unspecified. Route-specific preferences
belong in the journey; saved defaults belong in Settings.

Both endpoints remain accessible for editing. A picker preserves the current
journey until the replacement point is committed. Cancellation returns to the
existing journey.

## Guidance

Keep the current leg, distance/time, and essential progress actions visible in the
compact view. Put longer timelines and optional controls in the expanded view.
Replacement journeys require an explicit selection; an alert must not silently
switch the route.

## Content and controls

Use one sharing entry point for a place or journey, with system sharing and
clipboard options. Keep labels concise, messages actionable, and technical
diagnostics in maintenance tools. Reuse bundled icons and the project logo.

Check text expansion, right-to-left layout, script shaping, focus, and touch targets
on a device. Follow [localisation conventions](localisation.md) when adding text.
