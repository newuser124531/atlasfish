# Known issues

This page records current limitations and the validation still needed for release
maintenance. Version history belongs in the [changelog](CHANGELOG.md).

## Mangrove reviews

- Search uses downloaded and cached scores. Automatic refresh checks the place
  you open, so neighbouring results may show scores fetched at different times.
- The installed browser must return the sign-in URL to Newuser Atlas. Choose Newuser Atlas
  if the browser asks which app to open. If a map session needs to connect
  reviews, retry from **OpenStreetMap account**.
- If Newuser Atlas shows **Checking the OpenStreetMap account…**, the browser return
  arrived. The next steps depend on the OSM account, Mangrove registration and
  Sailfish Secrets. See [Sign-in troubleshooting](docs/mangrove.md#sign-in-troubleshooting).
- Offline mode can read local reviews and save drafts. Publishing and live
  refresh depend on the service and a connection.

## Routing and public transport

- Native alternatives use a bounded set of avoidance profiles. A journey may have
  one calculated route; this is not a general k-shortest-path search.
- Offline network results estimate movement through the network. Timetables and
  live departures require the corresponding data or online service.
- Live updates, recovery from a missed connection, and replacement journeys depend
  on provider coverage, connectivity, and location quality. HERE and Transitous
  offer different refresh behaviour.
- Some native map transit steps lack a verified individual duration. Those times
  are left unspecified.

## Location

Additional radio lookups require a permitted scan or a readable serving LTE
cell. Carrier, OS policy, API entitlement, and database coverage can all
limit results. An unchanged network estimate does not demonstrate movement.
The system can use the same underlying database as a selected service.
Android delivery logs often omit the coordinates sent to an individual app.
The comparison lists those events separately from Android system fixes.

Location availability and accuracy depend on Sailfish OS and the device. Without
a usable position, choose a route origin manually. Existing manual endpoints
remain editable when a position becomes available. The planned steps shown
during acquisition use the estimated start. They can change when a fresh
position arrives. Approximate directions may lag several turns near closely
spaced streets or parallel sections. Repeated estimates alone cannot
establish movement or satellite reception.

## Languages and voices

Translation coverage varies across inherited and application-specific text.
Some status and error messages still fall back to the reference language. Font
shaping, right-to-left layout, and text fit need testing across supported devices.

Optional voice availability depends on publisher checksums, the bundled runtime
and installed phrase catalogues. A language can support public transport speech
without native road turn prompts. [Voice guidance](docs/voices.md) explains these
differences.

## Storage and accounts

A locked or unavailable Secrets service can require another sign-in. Older device
backups may retain credentials from earlier storage formats. External filesystems
may not support the permissions required for private bookmark backups.

## Validation record

The Newuser Atlas 1.0.1 ARM64 Harbour package passed Jolla’s RPM validator. The
maintainer confirmed voice navigation, music pause and resume, and HERE journey
planning after retrying the saved-key operation. [Device validation](docs/production-validation.md)
tracks the checks for each package.

Newuser Atlas 0.5.4 passed native ARM64 compilation, linked dependency API checks and
final RPM checks. Installation, launch, maps, routing, and voice were reported
working on Jolla Phone (2026), Sailfish OS 5.2.0.22. See the
[package and device record](docs/production-validation.md) for the exact checksum
and scope.

Battery measurements, broad language/layout coverage and the complete
interruption matrix remain maintenance work. System libraries and the prebuilt
speech runtime require their own security and licensing maintenance. The
[dependency review](docs/dependencies.md) records the selected native revisions
and advisory-query limits.
