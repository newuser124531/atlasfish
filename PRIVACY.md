# Privacy

Newuser Atlas stores maps, bookmarks, tracks, saved places, preferences, downloaded
voices and offline transport data on the device. Online features communicate
with the services listed below.

## Mangrove place reviews

When online, Newuser Atlas fetches reviews for the eligible place you open. It sends
the public place name, coordinates, and uncertainty to `api.mangrove.reviews`.
These requests can reveal places of interest and the network address making the
request. They do not include your GPS position, saved locations, or drafts.
**My reviews** looks up contributions by the signed-in Mangrove identity.
Offline, Newuser Atlas shows downloaded or cached reviews. Reconnecting never
publishes a draft. **About Newuser Atlas → Diagnostics → Clear review cache** removes
public snapshots and keeps downloaded maps, drafts, and credentials.

Drafts include a public place identifier, score, text, optional chosen name, edit time and, when available, the associated reviewer identifier. They remain in the application's private data directory after sign-out. These files are protected by filesystem permissions and are not separately encrypted. Delete individual drafts in **My reviews**. Drafts are never automatically submitted.

Signing in to OpenStreetMap authorises map editing and connects Mangrove reviews.
Newuser Atlas sends Mangrove a short-lived OpenStreetMap ID token and the public
signer client identifier. Newuser Atlas does not save the ID token. Pending map edits
can upload. For an existing editor session, Newuser Atlas checks the numeric account
ID before connecting reviews. **Link MapComplete reviews** opens the official
Mangrove page to associate an existing key with your reviewer identity.

The editor and review sessions use separate owner-only Sailfish Secrets. A
linked review secret also contains a local binding to the editor session.
Signing out of OpenStreetMap clears linked reviews and requests review-session
revocation when the session is unlocked and online.

Publishing sends the public place, chosen rating, optional text, and chosen nickname to the signer and the signed review to Mangrove. New reviews use [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Edits retain the existing licence. Public records can be linked by reviewer identity and reused by other applications. Edits and deletions are signed actions. Older copies can remain in downloaded maps, archives, and third-party services. See [Open Reviews data terms](https://open-reviews.net/about/open-data/). Copying a review or its link places it on the system clipboard. Avoid sharing unredacted screenshots or browser callback links.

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
| Map discovery and downloads | CoMaps metadata service and selected mirrors: map/version requests, application headers, and network metadata |
| Public transport and live updates | Transitous: endpoints, journey time, preferences, and itinerary identifiers; position can be used for replacement journeys |
| Online positioning | beaconDB and, with an enabled and unlocked key, HERE receive nearby Wi-Fi access point addresses and available LTE cell and network codes. Only HERE receives its API key. |
| Optional HERE integration | HERE: routing inputs, location, and the configured service key |
| Offline transport data downloads | Selected dataset source: requested region and data |
| Online postcode lookup | Postcodes.io: the complete postcode when local lookup does not resolve it |
| OpenStreetMap sign-in and contributions | OpenStreetMap: authorisation, profile and submitted edits, or notes |
| Voice downloads | Official release delivery services: requested model asset and network metadata |
| Sharing and external applications | The information selected for the receiving application |

Services can receive the device's IP address and ordinary connection metadata.
Transitous requests identify Newuser Atlas and its public project contact,
`newuser124531@proton.me`, in the User-Agent header. This address belongs to the
project; the header does not contain the device user's email address.

Provider retention policies apply independently of Newuser Atlas. Browser cookies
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
Newuser Atlas also uses online positioning automatically unless you previously
chose Sailfish only. Disable **Online positioning** under **Map and display**
to cancel these requests. A scan can reach beaconDB and HERE independently
over HTTPS while the map needs a position or during background guidance.
HERE requires an unlocked key and can charge for requests. Disable HERE
under **Transport services** to exclude it. Each service normally receives
at most five requests per minute. A recent precise satellite fix pauses scans.

Both services can infer your position. Newuser Atlas excludes hidden networks,
names ending in _nomap and locally administered addresses. It sends no
Wi-Fi names, subscriber numbers, or handset identifiers in the lookup.
The app does not change phone settings. Motion filtering runs locally.

The optional two-minute comparison makes new accepted positions available
over a local socket in a private directory to a process running as the same
phone user. Only start it on a trusted device. Stop it under **About Newuser Atlas → Diagnostics**. The supplied diagnostic compares coordinates on the phone and prints
only timing, accuracy, counts, and relative distances. It does not collect
credentials, raw location dumps, or coordinates in the report.

## Diagnostics

Application diagnostics are opt-in and record event metadata instead of raw
message text. Helper processes and inherited components can produce additional
output. Review logs and screenshots before sharing them. Screenshots can reveal
Home/Work labels, coordinates, current-position routes, and distances to public
places.

Build reports, source-review exports, private marker lists, and device samples
remain local to the development workflow. Repository history and historic release
assets are reviewed separately before a change in distribution. See
[release evidence](docs/audit-workflow.md).
