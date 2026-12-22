# AtlasFish 0.5.4-29

This test build requests network positions independently while satellite
positioning starts. Live route matching still requires a reading less than
20 seconds old with reported horizontal uncertainty of 100 m or better.

Open **Settings → Positioning** to see how quickly AtlasFish received a
qualifying fix and how long it has gone between updates. The first-fix timer
starts with the location session. Try **beaconDB** for a key-free lookup or
**HERE** with your own compatible Network Positioning API key. Both options
are off by default. Enabling one sends nearby Wi-Fi access point addresses
and available serving LTE cell identifiers to the selected service during
location use. Data and service charges may apply.

Coverage varies. An Android navigation app and its vendor’s public API can
give different results. This prerelease needs testing on Sailfish hardware.

This build also includes the journey start, spoken preview and turn review
changes from 0.5.4-27 and 0.5.4-28.

Speech runtime source and notices are available in the
[0.5.4 speech source archive](https://github.com/newuser124531/atlasfish/releases/download/v0.5.4/atlasfish-0.5.4-speech-sources.zip).
