# Harbour prerelease

The Harbour package uses `harbour-atlasfish` for the RPM, launcher, and installed
application files. The Qt settings, OpenStreetMap callback, and Sailfish Secrets
identity continue to use `app.atlasfish` and `atlasfish`. Close the old app and
back up saved places and tracks before switching package names.

## Local build and publication

Use `ci/publish-harbour.sh` from the maintainer ZIP. It runs in the existing
Sailfish OS 5.2.0.15 ARM64 image, validates the final RPM with the pinned Jolla
validator, and runs the native dependency and downloadable voice checks.
The local SDK build leaves the validator log and the SDK library receipt in
`build/output/`. After a failed build, rerun from the same extraction folder
to reuse the verified source and bootstrap downloads. A dependency metadata
repair can also reuse the compiled package staging tree from the validator log
when the managed source manifest matches.

The script publishes `v1.0.1` as a GitHub prerelease after verifying the uploaded
RPM, source ZIP, and checksums. It pushes the release tag from the verified
source commit. GitHub's default release stays stable. It can resume an
interrupted upload from the same build folder.

## Device checks

1. In Harpoon, enable prereleases for AtlasFish. Select the ARM64 Harbour RPM.
2. Start AtlasFish from the launcher. Check saved places, offline search,
   OpenStreetMap sign-in, review refresh, and route planning.
3. Download a voice. With your usual music player active, test a voice prompt
   and listen for playback to resume. Verify a real guidance prompt as well.
4. Check location outdoors and indoors and compare a Transitous journey.
   Check account callbacks and file sharing, including a file on a memory card.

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
