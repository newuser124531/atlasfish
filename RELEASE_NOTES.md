# AtlasFish 0.5.4-26

AtlasFish starts requesting satellite positions while loading the maps. A silent
receiver that reports an error or inactive state gets another start request.
An active receiver keeps its session while searching for satellites.

Open **Settings → About AtlasFish → GPS receiver** to see how long the first
fresh native fix took and its reported accuracy. The timer excludes cached
positions and network estimates. Satellite counts appear when available.
These details stay in memory and contain no coordinates.

You can still preview a route while waiting. The accuracy requirement for
turn guidance remains 100 m or better.

Speech runtime source and notices are available in the
[0.5.4 speech source archive](https://github.com/newuser124531/atlasfish/releases/download/v0.5.4/atlasfish-0.5.4-speech-sources.zip).
