// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

.pragma library

var nativeCategories = {
    category_wifi: "wlan",
    category_transport: "train",
    category_hospital: "health",
    category_post: "mail"
}

var outlineCategories = {
    category_eat: "dining",
    category_hotel: "rooms",
    category_food: "groceries",
    category_tourism: "tourism",
    category_fuel: "fuel",
    category_parking: "parking",
    category_shopping: "shopping",
    category_secondhand: "secondhand",
    category_atm: "atm",
    category_nightlife: "nightlife",
    category_children: "children",
    category_bank: "bank",
    category_entertainment: "entertainment",
    category_water: "water",
    category_pharmacy: "pharmacy",
    category_recycling: "recycling",
    category_rv: "motorhome",
    category_police: "police",
    category_toilet: "toilets",
    cmf_restaurant: "dining",
    cmf_cafe: "cafe",
    cmf_bar: "nightlife",
    cmf_pub: "pub"
}

function category(key) {
    var nativeName = nativeCategories[key]
    if (nativeName)
        return "image://theme/icon-m-" + nativeName
    var outlineName = outlineCategories[key]
    return outlineName ? Qt.resolvedUrl("../../icons/outline/" + outlineName + ".svg") : "image://theme/icon-m-search"
}
