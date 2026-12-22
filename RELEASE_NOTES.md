# AtlasFish 0.6.0-6 · local test build

You can now use one OpenStreetMap authorisation for map editing and Mangrove reviews. Under **Settings → My reviews**, select **Sign in with OpenStreetMap** and choose **Connect Mangrove reviews**. Existing editors need to confirm the same account once. Only a separate tap on **Publish review** sends a contribution.

**Sign in separately** keeps the review login independent. It also works as an alternative while the signer operator enables shared login for AtlasFish. The app includes its public client registration. Signing out of the editor ends linked review sessions. Drafts stay on the phone.

The map and full-screen results share a single row of pills. Tap **List** to see all results or **Map** to return with the same filters. **Open at…** suggests **Open now** and also offers a specific date and time. Tap **Done** to apply your choice or choose **Any time** to clear it. The selected category is highlighted on the map.

**Clear review cache** is now under **About AtlasFish → Diagnostics**. The action keeps downloaded maps and drafts. Review preferences and **My reviews** stay in Settings.

Search shows ratings and review counts from downloaded maps and cached reviews. Tap **Rating** to combine a minimum rating with opening hours. Tap a place's rating to read its reviews.

The list and map now reuse results immediately while a local search finds more matches. Search skips review text and author names and reuses exact scores across queries.

**Settings → Reviews** defaults to **Automatic** and preserves an existing choice. Automatic sends the selected public place to Mangrove for live updates. It falls back to local data without a connection. Choose **Offline only** to stay local even when connected. **My reviews** keeps drafts across restarts. Only genuine public contributions belong on the public service.

See the [guide](docs/user-guide.md), [privacy policy](PRIVACY.md) and [sign-in and device checklist](docs/mangrove.md). This candidate is for private testing.
