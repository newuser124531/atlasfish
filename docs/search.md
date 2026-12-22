# Search and saved places

Search finds places in downloaded maps and, by default, the labels you give
saved places. A saved label such as **Library North** appears before ordinary map
results when you search for it. Saved results are marked and show their list.

Exact saved-label matches come first, followed by prefixes, partial phrases and
matches containing all query words. Matching ignores case, accents and repeated
whitespace. You can also enter the words in a different order. All saved-place
lists are searched, including lists hidden on the map.

Use **Search saved labels** above the results to include or exclude these
matches. The choice is remembered between sessions and applies to ordinary
search and route endpoint selection. Turning it off retains normal map search.
Editing, deleting or importing a saved place updates subsequent results.

Select a saved result to open that saved place. When choosing a route endpoint,
selecting it uses its label and coordinates. The label matching happens locally.

Opening-hours filters apply to places with verified map information. Saved
labels have no verified hours and are excluded while **Open now** or a chosen
opening time is active. Clear that filter to include saved labels again.

See [route planning](routing.md) for endpoint defaults and swapping.

## Search the map and opening hours

Tap **Where to?** or a category such as **Restaurant** on the map. Scroll
sideways to see more categories. The highlighted category follows the current
search. The first button names the view it opens. Tap **List** beside the
bulleted list icon to open full-screen results. Tap **Map** beside the pin to
return. Both views retain the query, hours and rating. Expand the smaller
results panel independently to browse while keeping the map in view.

The same hours and rating filters are available in both views. With no hours
filter, **Open at…** suggests **Open now**. Select **Open at a specific time**
to set a date and local time. Choose **Done** to apply a choice or **Cancel**
to keep the existing filter. Tap the active hours pill and choose **Any time**
then **Done** to clear it. Recorded hours can be incomplete or outdated.

## Home and Work shortcuts

Open **Settings → Home & Work**. Choose **Change address**, **Use current
location** or **Choose on map** to set each shortcut. A usable position is needed
for **Use current location**. If a selected map point is available, the page also
offers an action to save it directly.

The **Walk**, **Transit**, **Drive** and **Cycle** buttons request directions to
the saved point. **Clear saved place** removes that shortcut after confirmation.
These shortcuts are separate from the favourite lists opened through **Saved
places**. Both can disclose private locations in screenshots, shared links or
exports; see [sharing screenshots safely](sharing-screenshots.md).

## Favourite lists

Open **Settings → Saved places** or the map's favourites button. Select a list to
browse its places. The pull-down menu offers **Import Favourites**, **Export all
Favourites**, **Hide all** and **Create a new list**. Hiding a list changes its map
visibility; saved-label search still includes hidden lists when enabled.

Review labels and exact positions before sharing an exported file. Image
redaction does not remove private data from an accompanying favourites export.

## Review scores

The star control applies a minimum score alongside any opening-hours rule, before results count toward the native search limit. The map overlay and list use the same filtered set. A place without a verified rating appears only with **Any rating**. This also applies to private saved labels. Classification stars for hotels are independent of review scores. Results already on screen are filtered immediately. The worker continues looking for matches beyond the initial list and skips decoding review text. Changing the filter cancels the old search. A selected place receiving a new rating updates the matching list and map without restarting search. No service is queried to fill result rows. See [review data and matching](mangrove.md).
