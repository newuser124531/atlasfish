# AtlasFish 0.5.4-30

Open **Settings → About AtlasFish → Diagnostics** for logging, GPS receiver
status, location quality and the two-minute local comparison.

**Online positioning is automatic by default.** When Sailfish permits online
location and a precise satellite fix is unavailable, AtlasFish sends nearby
Wi-Fi access point addresses and available LTE cell identifiers to beaconDB.
With an enabled, unlocked key it also queries HERE Network Positioning.
Both services can infer your position. Mobile data and HERE charges may apply.
An explicit Sailfish-only setting is preserved. Switch off **Online positioning**
in **Map and display** to use Sailfish alone.

Replace or unlock a HERE key under **Transport services → HERE credentials**.
A transport plan may lack access to Network Positioning. The two providers
retry independently. Live guidance still requires a reading under 20 seconds
old with reported uncertainty of 100 m or less.

**Offline maps** remains the map manager. Timetables and offline departures
are unchanged. **Map and display** now identifies the OpenStreetMap profile.

Speech runtime source and notices are available in the
[0.5.4 speech source archive](https://github.com/newuser124531/atlasfish/releases/download/v0.5.4/atlasfish-0.5.4-speech-sources.zip).
