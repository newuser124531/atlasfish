# AtlasFish 0.5.4-22

AtlasFish now requests Sailfish GNSS immediately when navigation or track
recording needs a precise position. The GNSS request stays active while the
combined location provider reconnects, and fixes can reach the app directly.
Devices without the native provider use the Qt satellite source.

On Sailfish OS, the map can show a recent last known position or a fresh coarse
estimate while it waits for a measured fix. The marker shows whether the
position is approximate or last known and includes the reported accuracy.
Turn-by-turn guidance and track recording still require a fresh, accurate fix.

AtlasFish keeps its location request active for up to a minute during a brief
app switch. **My position** can still centre the map when a measured fix takes
longer to arrive.

Speech runtime source and notices are available in the
[0.5.4 speech source archive](https://github.com/newuser124531/atlasfish/releases/download/v0.5.4/atlasfish-0.5.4-speech-sources.zip).
