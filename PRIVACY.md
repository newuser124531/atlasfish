# Privacy

AtlasFish stores maps, bookmarks, tracks, saved places, preferences, downloaded
voices and offline transport data on the device. Online features communicate
with the services listed below.

## Mangrove place reviews

**Automatic** is the default for a new installation or an upgrade with no saved choice. AtlasFish keeps an existing preference. Without a connection it shows downloaded or cached reviews and can refresh the current place when connectivity returns. Reconnecting never publishes a draft.

Choose **Settings → Reviews → Offline only** to prevent review lookups. The reviews feature makes no network requests in this mode. Search and map results read installed maps and any previously saved review snapshots locally. Switching to Offline only stops new requests. It cannot recall a request already sent.

**Automatic** sends the selected eligible map feature's public name, coordinates and uncertainty to `api.mangrove.reviews`. These requests can reveal places of interest and the network address making the request. They do not include the phone's GPS position, Home or Work labels, bookmark names or the contents of drafts. My reviews requests geographic contributions by the connected reviewer identifier. **About AtlasFish → Diagnostics → Clear review cache** removes public snapshots and keeps downloaded maps, drafts and credentials.

Drafts include a public place identifier, score, text, optional chosen name, edit time and, when available, the associated reviewer identifier. They remain in the application's private data directory after sign-out. These files are protected by filesystem permissions and are not separately encrypted. Delete individual drafts in **My reviews**. Drafts are never automatically submitted.

Review sign-in is optional. Choosing **Connect Mangrove reviews** authorises map editing and links your OpenStreetMap identity to a persistent reviewer identity. Pending map edits can upload. AtlasFish sends a short-lived OpenStreetMap ID token and its public client identifier to `signer.mangrove.reviews`. An existing map account is checked against the numeric OpenStreetMap user ID before linking. The editing token stays with OpenStreetMap. AtlasFish does not save the ID token. **Sign in separately** opens the signer and OpenStreetMap in your browser without connecting the editor session.

The review session uses a separate owner-only Sailfish Secret. For linked accounts that secret also contains a local fingerprint of the editor credential to prevent unlocking reviews with a different session. The fingerprint stays on the device. Signing out of OpenStreetMap disconnects linked reviews. Signing out of reviews clears the local session and attempts remote revocation when Automatic is enabled and the session is unlocked and online. If removal fails, retry sign-out. A locked or unreachable remote session may remain valid until expiry. Signing out does not delete contributions.

Publishing sends the public place, chosen rating, optional text and chosen nickname to the signer and the signed review to Mangrove. New reviews use [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Edits retain the existing licence. Public records can be linked by reviewer identity and reused by other applications. Edits and deletions are signed actions. Older copies can remain in downloaded maps, archives and third-party services. See [Open Reviews data terms](https://open-reviews.net/about/open-data/). Copying a review or its link places it on the system clipboard. Avoid sharing unredacted screenshots or browser callback links.

## Local storage and accounts

HERE keys and OpenStreetMap tokens use Sailfish Secrets. Sign-in credentials are
entered in the service's browser flow; the application uses its resulting token.
The OAuth client identifier and callback scheme are public application metadata.

A locked or unavailable Secrets service can require another sign-in. Old backups
may contain tokens from earlier storage formats. Removing a local token does
not revoke the corresponding service authorisation.

Automatic bookmark backups default to application storage. Explicitly selected
external folders and existing backups are retained. Private file permissions do
not encrypt every application file, and filesystem support can affect backup
availability.

## Online services

| Feature | Service and request data |
|---|---|
| Map discovery and downloads | CoMaps metadata service and selected mirrors: map/version requests, application headers and network metadata |
| Public transport and live updates | Transitous: endpoints, journey time, preferences and itinerary identifiers; position can be used for replacement journeys |
| Online positioning | beaconDB and, with an enabled and unlocked key, HERE receive nearby Wi-Fi access point addresses and available LTE cell and network codes. Only HERE receives its API key. |
| Optional HERE integration | HERE: routing inputs, location and the configured service key |
| Offline transport data downloads | Selected dataset source: requested region and data |
| Online postcode lookup | Postcodes.io: the complete postcode when local lookup does not resolve it |
| OpenStreetMap sign-in and contributions | OpenStreetMap: authorisation, profile and submitted edits or notes |
| Voice downloads | Official release delivery services: requested model asset and network metadata |
| Sharing and external applications | The information selected for the receiving application |

Services can receive the device's IP address and ordinary connection metadata.
Transitous requests identify AtlasFish and its public project contact,
`newuser124531@proton.me`, in the User-Agent header. This address belongs to the
project; the header does not contain the device user's email address.

Provider retention policies apply independently of AtlasFish. Browser cookies
are managed by the browser used for sign-in.

## User controls

- Use downloaded maps and compatible offline transport data when online requests
  are unnecessary.
- Disable online postcode lookup in Settings to keep that fallback off.
- Control live journey updates through the transport settings.
- Choose what to share through the system share sheet.
- Sign out and revoke obsolete service authorisations when retiring an account or app.

Installed voice models synthesise speech locally. Downloading a model does not
send navigation text to the model host. OpenStreetMap contributions are public;
queued edits can upload when the account is signed in.

## Positioning

The default positioning clients use Sailfish location services under the
phone's location policy. Sailfish can have its own online providers enabled.
AtlasFish also uses online positioning automatically unless you previously
chose Sailfish only. Disable **Online positioning** under **Map and display**
to cancel these requests. A scan can reach beaconDB and HERE independently
over HTTPS while the map needs a position or during background guidance.
HERE requires an unlocked key and can charge for requests. Disable HERE
under **Transport services** to exclude it. Each service normally receives
at most five requests per minute. A recent precise satellite fix pauses scans.

Both services can infer your position. AtlasFish excludes hidden networks,
names ending in _nomap and locally administered addresses. It sends no
Wi-Fi names, subscriber numbers or handset identifiers in the lookup.
The app does not change phone settings. Motion filtering runs locally.

The optional two-minute comparison makes new accepted positions available
over a local socket in a private directory to a process running as the same
phone user. Only start it on a trusted device. Stop it under **About AtlasFish → Diagnostics**. The supplied diagnostic compares coordinates on the phone and prints
only timing, accuracy, counts and relative distances. It does not collect
credentials, raw location dumps or coordinates in the report.

## Diagnostics

Application diagnostics are opt-in and record event metadata instead of raw
message text. Helper processes and inherited components can produce additional
output. Review logs and screenshots before sharing them. Screenshots can reveal
Home/Work labels, coordinates, current-position routes and distances to public
places. See [sharing screenshots safely](docs/sharing-screenshots.md) for a
publication checklist and the scope of the example-image redactions.

Build reports, source-review exports, private marker lists and device samples
remain local to the development workflow. Repository history and historic release
assets are reviewed separately before a change in distribution. See
[release evidence](docs/audit-workflow.md).
