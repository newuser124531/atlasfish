# Build and publish the Harbour release

The Harbour package uses `harbour-atlasfish` for the RPM, launcher, and installed
application files. The Qt settings, OpenStreetMap callback, and Sailfish Secrets
identity continue to use `app.atlasfish` and `atlasfish`. Close the old app and
back up saved places and tracks before switching package names.

## Local build and publication

Use `ci/publish-harbour.sh` from the source ZIP and set
`ATLASFISH_RELEASE_VISIBILITY` to match the intended repository visibility.
For public distribution, confirm the [CoMaps map delivery arrangement](cdn-compliance.md).
The build runs in the existing
Sailfish OS 5.2.0.15 ARM64 image, validates the final RPM with the pinned Jolla
validator, and runs the native dependency and downloadable voice checks.
The local SDK build leaves the validator log and the SDK library receipt in
`build/output/`. After a failed build, rerun from the same extraction folder
to reuse the verified source and bootstrap downloads. A dependency metadata
repair can also reuse the compiled package staging tree from the validator log
when the managed source manifest matches.

After the native checks pass, the script fast-forwards `main` and tags the
verified source as `v1.0.9`. It downloads the GitHub draft assets again and
checks that they match the local build before publishing the prerelease.
Rerun it from the same folder to resume an interrupted upload.
The local build restores the same CoMaps source bundle as version 1.0.8 if the
archive is missing from the development ZIP. It verifies both the previous
release ZIP and the extracted vendor archive. The release source ZIP includes it and
the repository records its checksum. Subsequent builds from that ZIP restore
CoMaps and its submodules from the bundled source.

## Promote to stable

After on-device testing, verify the tag and the published RPM and source
checksums. In GitHub’s release editor, set the release label to **Latest** and
save. AtlasFish 1.0.8 was promoted with the same tag, RPM, and source ZIP used
for its prerelease. [AtlasFish 1.0.8](https://github.com/newuser124531/atlasfish/releases/tag/v1.0.8)

## Device checks

1. Install the ARM64 Harbour RPM. For the first switch, follow the [Harpoon migration instructions](../INSTALL.md#switch-from-the-original-atlasfish-package).
2. Start **Atlas** from the launcher. Check the compass-rose icon and the **Newuser Atlas** name in About. Check saved places, offline search,
   OpenStreetMap sign-in, review refresh, and route planning.
3. Download a voice. With your usual music player active, test a voice prompt
   and listen for playback to resume. Verify a real guidance prompt as well.
4. Check location outdoors and indoors and compare a Transitous journey.
   Check account callbacks and file sharing, including a file on a memory card.
5. Save a HERE key, close and reopen Atlas, and plan a journey using HERE.

The Harbour build uses Sailfish's standard permissions. The native package's
additional profile grants the direct Speech Note and MPRIS integrations extra
access. The downloadable voice player in both variants requests Sailfish
navigation audio focus through the standard Audio permission. Test the
pause/resume or ducking behaviour on the phone with the player you use. Indoor
enhancements that need direct radio observations can fall back to regular
system positioning under Sailjail.

The build records the binary and source RPM names, licences, and checksums of
the SDK libraries copied into the private voice folder. Their SDK licence files
are bundled when provided by the package. Use the SDK receipt to review the
corresponding source availability and redistribution terms for a Store release.

To collect recent app and sandbox diagnostics after testing, run
`ssh defaultuser@192.168.68.57 'journalctl --user -b --no-pager | grep -iE "atlasfish|sailjail|resource.manager" | tail -n 100'`.
