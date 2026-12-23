# Known issues

These limitations apply to the 0.6.0 series. See the [changelog](CHANGELOG.md)
for changes by RPM release.

## Mangrove reviews

- Review coverage varies by place and map download. Search ratings use downloaded
  and cached scores. **Automatic** refreshes the place you open, so scores across
  a search results list can have different ages.
- Maps can contain only the reviews available when they were built. In **Offline
  only**, you can read local reviews and save drafts. Live updates and publishing
  need a connection, and publication requires a review sign-in.
- If the OpenStreetMap account link is unavailable, use **Sign in separately**
  under **My reviews**. The two sessions have their own lifecycle.
- A renamed or moved place can affect matching. The [review guide](docs/mangrove.md)
  explains cached results, account linking, and what is shared.

## Routing and public transport

- Native alternatives use a bounded set of avoidance profiles. A journey may have
  one calculated route; this is not a general k-shortest-path search.
- Offline network results estimate movement through the network. Timetables and
  live departures require the corresponding data or online service.
- Live updates, recovery from a missed connection and replacement journeys depend
  on provider coverage, connectivity and location quality. HERE and Transitous
  offer different refresh behaviour.
- Some native map transit steps lack a verified individual duration. Those times
  are left unspecified.

## Location

Additional radio lookups require a permitted scan or a readable serving LTE
cell. Carrier, OS policy, API entitlement and database coverage can all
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
shaping, right-to-left layout and text fit need testing across supported devices.

Optional voice availability depends on publisher checksums, the bundled runtime
and installed phrase catalogues. A language can support public transport speech
without native road turn prompts. [Voice guidance](docs/voices.md) explains these
differences.

## Storage and accounts

A locked or unavailable Secrets service can require another sign-in. Older device
backups may retain credentials from earlier storage formats. External filesystems
may not support the permissions required for private bookmark backups.

## Compatibility and validation

AtlasFish 0.5.4 passed native ARM64 compilation, linked dependency API checks and
final RPM checks. Installation, launch, maps, routing and voice were reported
working on Jolla Phone (2026), Sailfish OS 5.2.0.22. See the
[package and device record](docs/production-validation.md) for the exact checksum
and scope.

The 0.6.0-8 package uses the application code from 0.6.0-7. The historical
validation record above covers the exact 0.5.4 RPM. Review account linking,
network recovery and device-lock flows have a separate
[Jolla checklist](docs/mangrove.md#jolla-acceptance-checklist).

Battery measurements, broad language/layout coverage and the complete
interruption matrix remain maintenance work. System libraries and the prebuilt
speech runtime require their own security and licensing maintenance. The
[dependency review](docs/dependencies.md) records the selected native revisions
and advisory-query limits.
