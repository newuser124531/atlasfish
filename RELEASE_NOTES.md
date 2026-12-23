# AtlasFish 1.0.5 prerelease

AtlasFish brings offline maps and search, spoken driving, cycling, and walking
directions, and public transport planning to Sailfish OS.

AtlasFish now checks for a saved Mangrove session as soon as the OpenStreetMap
login is available. It can recover the link while the network comes up and
retry if the signer is temporarily unavailable.

The ARM64 package is `harbour-atlasfish-1.0.5-1.aarch64.rpm`. In Harpoon, enable
prereleases for AtlasFish, then choose **Check now → Update**. If you still
have the original `atlasfish` package, back up saved places and tracks, then
uninstall it. In Harpoon, enable **App settings → Show advanced settings →
Allow a different package name**, check for updates, and install AtlasFish.

To test the fix, connect Mangrove and open **My reviews → Published**. Then
close AtlasFish, reopen it from the launcher, and check that Published loads
without another browser sign-in.

Thanks to everyone who tested AtlasFish and shared feedback on the Sailfish OS forum.

[Installation](https://github.com/newuser124531/atlasfish/blob/v1.0.5/INSTALL.md) ·
[Illustrated guide](https://github.com/newuser124531/atlasfish/blob/v1.0.5/docs/user-guide.md) ·
[Known issues](https://github.com/newuser124531/atlasfish/blob/v1.0.5/KNOWN_ISSUES.md) ·
[Licences](https://github.com/newuser124531/atlasfish/blob/v1.0.5/THIRD_PARTY_NOTICES.md) ·
[Speech runtime sources](https://github.com/newuser124531/atlasfish/releases/download/v0.5.4/atlasfish-0.5.4-speech-sources.zip)
