# AtlasFish 1.0.1 Harbour prerelease

This ARM64 test build is available as `harbour-atlasfish-1.0.1-1.aarch64.rpm`. Enable prereleases for AtlasFish in Harpoon to install it. If you have the original `atlasfish` RPM, close AtlasFish and back up your saved places and tracks before switching packages. The Harbour RPM uses the same application and settings identity.

- Made rating markers, voice status, and transport controls consistent with Sailfish theme icons.
- Kept the original basemap and matching search category artwork, route markers, direction arrows, and lane guidance.
- Moved the voice helpers and their non-platform library dependencies to private app directories. Downloaded voices request audio focus through Sailfish's navigation audio policy.

On the first run, check your saved places and OpenStreetMap account, then download a voice and try **Test Voice Directions** while your usual media player is playing. Playback behaviour depends on the player's response to Sailfish audio focus. The standard sandbox limits direct control of other players, Speech Note, and additional Wi-Fi and cell observations.
