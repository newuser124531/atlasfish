.pragma library
// Opaque map surfaces keep controls legible over both map styles.
function surface(dark) { return dark ? "#20252A" : "#FFFFFF" }
function card(dark) { return dark ? "#2D343B" : "#F1F4F7" }
function selected(dark) { return dark ? "#263E56" : "#E6EFFC" }
function accent(dark) { return dark ? "#A9CAFF" : "#245CAB" }
function ink(dark) { return dark ? "#F4F6F8" : "#20252A" }
function muted(dark) { return dark ? "#BDC6CF" : "#5F6368" }
function outline(dark) { return dark ? "#46515C" : "#DADCE0" }
function action(dark) { return dark ? "#A9CAFF" : "#2166B9" }
function actionInk(dark) { return dark ? "#102B50" : "#FFFFFF" }
function gold(dark) { return accent(dark) } // Legacy selected-state token.

function ambienceSurface(dark, highlight) {
    return Qt.tint(surface(dark), Qt.rgba(highlight.r, highlight.g, highlight.b, dark ? 0.13 : 0.07))
}

function luminance(color) {
    function linear(v) { return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4) }
    return 0.2126 * linear(color.r) + 0.7152 * linear(color.g) + 0.0722 * linear(color.b)
}

function contrastInk(color) { return luminance(color) > 0.179 ? "#000000" : "#FFFFFF" }

function ambienceInk(highlight, background) {
    var foreground = luminance(highlight), surface = luminance(background)
    var contrast = (Math.max(foreground, surface) + 0.05) / (Math.min(foreground, surface) + 0.05)
    return contrast >= 4.5 ? highlight : contrastInk(background)
}

function lineInk(color) {
    if (!color || !/^#[0-9a-fA-F]{6}$/.test(color)) return "#FFFFFF"
    var r=parseInt(color.slice(1,3),16),g=parseInt(color.slice(3,5),16),b=parseInt(color.slice(5,7),16)
    return contrastInk({r:r/255, g:g/255, b:b/255})
}
