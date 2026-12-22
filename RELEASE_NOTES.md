# AtlasFish 0.5.4-23

AtlasFish starts location acquisition as soon as the map opens. The Sailfish
GNSS subscription and the combined Qt positioning source run independently,
so a slow GeoClue startup or reconnect in Qt cannot hold up direct satellite
fixes. The combined source retries sooner when a fix has yet to arrive.

The map can show a labelled recent last known position or coarse estimate
while it acquires a fix. Guidance and track recording still require a fresh,
accurate fix.

Speech runtime source and notices are available in the
[0.5.4 speech source archive](https://github.com/newuser124531/atlasfish/releases/download/v0.5.4/atlasfish-0.5.4-speech-sources.zip).
