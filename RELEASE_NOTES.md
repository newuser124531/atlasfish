# AtlasFish 0.5.4-27

**Start journey** can now use a recent neighbourhood estimate. AtlasFish
shows the planned turns and keeps **Route overview** available while it
continues to request a precise position. This works for driving, cycling
and walking.

The estimate must be less than five minutes old and accurate to within
350 m according to the provider. Repeated readings keep their original time.

When a position less than 20 seconds old arrives with reported accuracy
of 100 m or better, AtlasFish automatically recalculates from that position
and starts live guidance. If the position expires, automatic progress
and spoken turns pause until location recovers.

The GPS receiver page under **Settings → About AtlasFish** measures the
first fresh satellite fix separately. Indoor satellite reception still
depends on the phone and its surroundings.

Speech runtime source and notices are available in the
[0.5.4 speech source archive](https://github.com/newuser124531/atlasfish/releases/download/v0.5.4/atlasfish-0.5.4-speech-sources.zip).
