# Migrating from CoMapsFish

AtlasFish uses its own application identity, storage and Secrets identifiers.
Both applications can remain installed while you transfer compatible data.
Keep the original data until AtlasFish has been checked.

## Maps

Close both applications. Use `migrate-maps.sh` from the source kit to copy complete
compatible map files:

```bash
printf 'Phone address: '
read -r atlasfish_phone
scp migrate-maps.sh "defaultuser@$atlasfish_phone:/home/defaultuser/atlasfish-migrate-maps.sh" &&
ssh -t "defaultuser@$atlasfish_phone" 'bash ~/atlasfish-migrate-maps.sh'
```

The helper retains the originals, compares copies and preserves different files
already present at the destination. It excludes partial downloads and map-update
state. Check available storage and verify the actual application paths before
running it. For maps on a card, supply the old absolute map directory as the
helper's argument on the phone.

The default internal data roots are `~/.local/share/app.comapsfish/comapsfish`
and `~/.local/share/app.atlasfish/atlasfish`. Keep separate writable directories
for the two applications.

## Saved data

Export bookmarks and tracks from the earlier app, then import them into AtlasFish.
Re-create saved addresses and preferences. Complete or back up pending
OpenStreetMap edits separately.

Compatible regional transport packs can be copied from the earlier application's
`Transport` and `Networks` folders into `offline-transit` in the AtlasFish folder
shown under **Settings → Map and display → Offline storage**. Preserve their
directory structure and check coverage after import. Optional voices may need
downloading again. AtlasFish moves its own packs together with maps when you change
its offline storage folder.

## Accounts

Sign in to OpenStreetMap through AtlasFish and enter any HERE key through the
transport service settings. Retire obsolete service authorisations when the older
application is no longer needed.

Transfer data through the supported export/import paths rather than copying whole
configuration directories. In particular, leave old tokens, Secrets data, transient
sessions, logs and pending downloads with the earlier application.

Check maps, saved places, routes and voice playback before removing the old app.
