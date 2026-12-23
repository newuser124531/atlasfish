// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

.pragma library

function category(key, dark) {
    // The four dining shortcuts share CoMaps' existing food artwork.
    if (key.indexOf("cmf_") === 0)
        key = "category_eat"
    return Qt.resolvedUrl("../../icons/categories/ic_" + key + (dark ? "_night" : "") + ".svg")
}
