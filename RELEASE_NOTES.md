# AtlasFish 0.5.4-28

With a voice installed and enabled, **Start journey** reads out the first
planned direction even when the phone only has a recent local estimate.
Use the arrows on the map to review other turns, tap the speaker between
them to repeat a direction, or choose a step in **Route overview**.

AtlasFish can update approximate directions from fresh network readings
with reported uncertainty up to 350 m. An approximate turn change needs
two observations showing forward movement on the same unambiguous stretch
of the planned route. A repeated position or a reading that could fall
on either side of a turn holds the current instruction. Approximate
distances are marked with ≈.

A reading less than 20 seconds old with reported accuracy of 100 m or
better enables precise route following automatically. Approximate readings
cannot mark a stop as passed, declare arrival or add to the recorded track.
A cached position alone cannot tell which way you are moving.

Speech runtime source and notices are available in the
[0.5.4 speech source archive](https://github.com/newuser124531/atlasfish/releases/download/v0.5.4/atlasfish-0.5.4-speech-sources.zip).
