# Native Mangrove reviews in AtlasFish 0.6.0

## Sign in to contribute

Reading reviews, filtering by rating and writing local drafts do not require sign-in. Use **Settings → Reviews → Automatic** to connect. Open **Settings → My reviews → Sign in with OpenStreetMap**. The same choice is available in the review editor. **OpenStreetMap profile** also has a shortcut to connect reviews.

- **Connect Mangrove reviews** signs in to the editor and reviews together. Confirm the account in the OpenStreetMap browser. This allows queued map edits to upload. AtlasFish shows what will be shared before you continue. Choosing the ordinary editor login alone never connects reviews.
- **Sign in separately** uses the registered Mangrove browser login for reviews only. Use it if the signer has yet to enable shared login for this client or if you want an independent review account. A failed link never opens another login automatically.

Open **My reviews → Published** to see reviews under your Mangrove identity,
including reviews you wrote in another app with that sign-in. Tap a row for
its actions. An entry without coordinates has no map action. Editing and
deleting a place review requires the original signing key.

If older MapComplete reviews still use a separate key, choose **Link MapComplete
reviews** in the My reviews pull-down menu. Use the same OpenStreetMap account
on the [Mangrove linking page](https://signer.mangrove.reviews/mapcomplete),
choose **Link the reviews**, then return to AtlasFish and tap **Refresh**.

An existing editor login needs a fresh authorisation to supply an ID token. The editor keeps its original access token. AtlasFish compares numeric account IDs obtained from OpenStreetMap before sending a new ID token to the signer. A different account, missing profile or timeout stops the link. If the existing editor session is locked, unlock it in the profile first. To change a linked account, sign out of OpenStreetMap first. To replace an independent review login, sign out under **My reviews**.

## Sign-in troubleshooting

Keep AtlasFish open while you authorise in the browser. Choose AtlasFish if
Sailfish offers an app chooser after authorisation.

- **Authorise in the browser, then return to AtlasFish.** The app is waiting
  for the registered return. If the attempt times out, start another attempt
  from **My reviews**.
- **Browser return received. Checking the OpenStreetMap account…** AtlasFish
  received the browser return and is checking the account and completing the
  sign-in. For a linked session, confirm the same account shown above the button.
- **Sign in separately** uses the signer’s OpenStreetMap flow for a reviews-only
  session. AtlasFish keeps your drafts if authorisation fails or is cancelled.
- **Could not save your Mangrove sign-in in Sailfish secure storage** means the
  sign-in reached the device’s session save. Include the number shown after the
  message in a bug report. AtlasFish keeps the current secure entry until the
  replacement has been saved. Its two review entries are separate from the
  OpenStreetMap editor’s session.

For an issue report, include the app version, browser, choice of sign-in and
visible status or error. Keep callback URLs and session details private.

## Registration and session handling

AtlasFish uses signer client `34505a6a-69ea-4c3b-9d7b-f694983231b0` by default. The separate login uses provider `osm` and the exact registered return address `atlasfish://oauth2/mangrove/callback`. The OpenStreetMap client is `WW3sS67nRLyZvCpmep1AtoyLJV_e35eEUJM09S-FO6k`. The editor has its own callback at `atlasfish://oauth2/osm/callback`. The identifiers are public. The signer operator must associate the two clients for shared login. Forks need their own registrations.

The combined login adds `openid` to the normal edit scopes. AtlasFish uses a random state and PKCE with S256. It consumes a matching callback once. Each link needs an explicit action. The signer receives a fresh `id_token` and the public signer `client_id` at `POST /auth/osm-id-token`. The token lasts 120 seconds. A fresh login starts the exchange alongside secure storage. An existing editor login first checks the ID, allowing up to 20 seconds. The app never persists an ID token or uses an editor access token for the exchange. The signer validates the ID token. An unknown client, refused token or network failure leaves the separate browser option available.

The separate login calls `/auth/login` with a random state and checks the exact scheme, authority, path, fragment fields, single-use state and five-minute deadline on return. A temporary network change preserves the pending browser return until expiry. Both paths confirm the reviewer DID via `/account` before saving the session. The public review name stays blank until entered. Signing in never posts a draft.

The two sessions use separate owner-only Sailfish Secrets. An encrypted linked review record includes a local binding to the editor session. AtlasFish checks that binding on unlock. After restarting, choose **Unlock reviews** under **My reviews**. A refused unlock keeps drafts intact. Session expiry (30 idle days or 180 days in total) requires another login. A refused signing request never triggers an automatic submission retry.

Signing out of reviews keeps map editing available. Signing out of OpenStreetMap clears a linked review session and leaves an independent one available. Sign-out requests revocation when online in Automatic mode with an unlocked session. A locked, offline or unreachable remote session can remain valid until expiry. A failed local deletion blocks restoration until the removal succeeds.

## Where the data comes from

The source overlay targets CoMaps Sailfish revision `cf7624006685c2c9bd6c94937939e7267a477c10`. The port already displayed downloaded reviews and an external editor link. The new place page retains the native review loader and star renderer, and replaces the web editing action with a Silica editor.

* The place page reads the selected feature's MWM reviews immediately. The pinned core supplies their author, date, text and score, newest first. These records lack the original signatures and reviewer identifiers required for reliable reconciliation.
* CoMaps checks whether the object supports reviews. Its local Mangrove formatter supplies the default public feature name, centre and geometry uncertainty in a geographic subject. The map feature index can change when an MWM is replaced. The stored subject stays usable in My reviews. A renamed or moved feature can require returning to the original draft. AtlasFish avoids an additional remote OSM object lookup. No bookmark name, GPS point, track or arbitrary long-press location is used as a new subject.
* A server hit must have a named geographic subject. Matching normalises case, accents, punctuation and whitespace and checks distance against the combined uncertainty, capped at 12 metres. This deliberately favours missing a marginal match over merging distant branches. Two identically named businesses at effectively the same point remain ambiguous. Search uses the public name and centre to six decimal places for cache lookups.
* Search uses a read-only snapshot of the local rating index and the core review loader on the search worker. The worker skips unrated candidates with no cached place at their coordinates, then checks the exact name. It reads numeric review records without decompressing the opinion or author. A bounded in-memory cache holds up to 8,192 sums and counts per search model, keyed by map identity and feature index. A star threshold and opening-hours rule run before the ranker counts emitted results. Normal geographic candidate limits still apply. The same filtered results feed the list and map. Hotel classification remains separate.
* Ratings from 0 through 100 map to stars with `1 + rating / 25`. A one-star review has a valid score of zero on the wire. AtlasFish displays the arithmetic mean of rated rows, with one decimal place, and counts all matched reviews. Text-only reviews do not lower the mean. Comparisons use the unrounded value. Mangrove's separate aggregate and credibility metrics can differ from the mean of this matched set.
* **Automatic** is the default when no preference exists. Explicit choices survive upgrades and network changes. While disconnected the current place displays local data. Connectivity events or a local interface check after disconnection can resume the read. No test request or area query is sent.
* In **Automatic**, opening an eligible place refreshes a missing or 15-minute-old snapshot. Switching places invalidates obsolete reads. Refreshes are asynchronous with a 350 ms selection delay and minimum request spacing, an 18-second timeout, a one-minute pause after HTTP 429, and smaller pages after HTTP 413. A transport failure leaves local data visible and backs off for a minute while the place stays selected. Other failures leave the last complete data available for a manual retry. There is no automatic submission retry.
* The reader requests the latest edits in pages of 50 with an offset and checks the original subject, root signature, date and deletion state. Only a complete, validated result replaces a place snapshot, including a verified empty list. An invalid response, a page larger than 1 MiB or a result over 5,000 entries fails the refresh. MWM and live lists are never added together.
* A publish action checks the latest server list for the current DID and original signature before asking the signer to sign. A conflicting version requires another explicit decision. The signer receives the session and review via HTTPS. The server receives the signed JWT as a plain-text POST body. Edits and deletes refer to the original signature using `urn:maresi:`. A successful submission updates the local view immediately. For up to 24 hours a cached acknowledgement protects against a read endpoint still returning the old version. A confirmed live snapshot supersedes the map until the cache is cleared or evicted.
* The public cache is limited to 96 places and 3 MiB. Drafts use separate atomic writes with an 8 MiB total limit. A failed save leaves the previous file intact. The editor saves changes after a short pause and on deactivation. Reconnecting and signing in never send drafts. Pending confirmation data is part of the public cache. Clearing it also removes the temporary protection against a delayed read.

## Jolla acceptance checklist

Use real downloaded maps and public places. The automated suite uses in-memory substitutes for the network and the secret service. **Never publish a test review to the public dataset.** Use an isolated fixture service for destructive tests or make only genuine changes to reviews you own.

- [ ] Upgrade an existing installation. Check bookmarks, navigation, offline maps, OSM profile and pending map edits. Verify **Automatic** is the initial review mode with no saved choice. Set **Offline only** and restart to verify that it persists.
- [ ] In flight mode, search a downloaded area with rated and unrated places. Compare the two result views. Try Any, 2+, 3+, 4+ and 5 with Open now and Open at. Clear each independently. Test a saved label, a route destination and a hotel.
- [ ] Tap a rating. Check dates, ordering, counts, attribution, text copying and long multilingual text in both orientations, both theme variants and at larger font sizes. Check a place without ratings and a bookmark carrying a private label.
- [ ] Start two drafts offline. Leave one without a rating, save another and restart the app and phone. Resume and locate both from My reviews. Cancel a deletion, confirm a draft deletion and clear the public cache in **About AtlasFish → Diagnostics**. Verify the other draft remains.
- [ ] Enable Automatic with connectivity. Switch rapidly between two branches, pull the connection during a refresh, then reconnect without changing settings. Verify that the stale place refreshes automatically. Confirm that the correct place, average and count update and no draft is published. Switch back to Offline only.
- [ ] Cancel before authorising and again in the browser. Verify the draft is present and no submission happened. Test ordinary OSM sign-in without linking reviews.
- [ ] Use **Connect Mangrove reviews** with a new editor login, then with an existing one. Check the identity, restart, choose **Unlock reviews** and verify that no browser login is needed for an unexpired session.
- [ ] Confirm the wrong OSM account in the browser during an existing login. The link must stop and the original editor must stay signed in. Verify that another identity cannot publish the previous draft.
- [ ] Test **Sign in separately**. Signing out of the editor must end a linked review session but leave a separate session intact. Signing out under **My reviews** must leave the editor available. Try a refused Secrets unlock and a refused deletion.
- [ ] With a permitted test service, check repeated taps, a lost response, a conflict, an edit and both branches of delete confirmation. Check immediate totals, stale reads, a later map update and a restart. Verify the OSM map editor still signs in separately.
- [ ] Inspect logs locally for accidental disclosure. Do not share raw callbacks, session data, user text, private labels, account identifiers or coordinates. Record the RPM version, mode, visible error and which step failed.

## References

[CoMaps review integration](https://www.comaps.app/news/2026-10-27/place-reviews/) · [Mangrove](https://mangrove.reviews/) · [Server API](https://docs.mangrove.reviews/) · [Signer API](https://docs.mangrove.reviews/signer/) · [Open Reviews technology](https://open-reviews.net/technology/) · [Sign-in and registration](https://open-reviews.net/technology/login/) · [Review standard](https://open-reviews.net/standard/) · [Aggregation](https://open-reviews.net/technology/aggregation/) · [Open data and licences](https://open-reviews.net/about/open-data/)
