// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

.import app.atlasfish 1.0 as CoMaps

// Titles for picking a route point of a Routing.PointType, which may replace a point. Not a library: it reads
// appInfo.
function pickTitle(type, replace) {
    switch (type) {
    case CoMaps.Routing.Start: return appInfo.localized(replace ? "change_start_location" : "choose_start_location")
    case CoMaps.Routing.Finish: return appInfo.localized(replace ? "change_destination" : "choose_destination")
    default: return appInfo.localized(replace ? "change_stop_along_route" : "placepage_add_stop")
    }
}

// The place page action that picks the place.
function pickActionTitle(type, replace) {
    switch (type) {
    case CoMaps.Routing.Start: return appInfo.localized(replace ? "change_start_location" : "p2p_from_here")
    case CoMaps.Routing.Finish: return appInfo.localized(replace ? "change_destination" : "p2p_to_here")
    default: return appInfo.localized(replace ? "placepage_replace_stop" : "placepage_add_stop")
    }
}
