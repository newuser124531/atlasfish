.pragma library
.import Sailfish.Silica 1.0 as Silica

// Use the same theme scale on pages and over the map.
function titleSize() { return Silica.Theme.fontSizeLarge }
function bodySize() { return Silica.Theme.fontSizeMedium }
function detailSize() { return Silica.Theme.fontSizeSmall }

// Map controls need a legible surface even over labels, roads and satellite-like detail.
function surface(dark) { return ambienceSurface(dark, Silica.Theme.highlightColor) }
function card(dark) { return Qt.tint(surface(dark), alpha(Silica.Theme.primaryColor, 0.075)) }
function selected(dark) { return Qt.tint(surface(dark), alpha(Silica.Theme.highlightColor, 0.20)) }
function accent(dark) { return ambienceInk(Silica.Theme.highlightColor, surface(dark)) }
function ink(dark) { return Silica.Theme.primaryColor }
function muted(dark) { return Silica.Theme.secondaryColor }
function outline(dark) { return alpha(Silica.Theme.primaryColor, 0.20) }
function action(dark) { return selected(dark) }
function actionInk(dark) { return ambienceInk(Silica.Theme.highlightColor, action(dark)) }
function gold(dark) { return accent(dark) }

function alpha(color, opacity) { return Qt.rgba(color.r, color.g, color.b, opacity) }

function ambienceSurface(dark, highlight) {
    return Qt.tint(dark ? "#1D2023" : "#FBFAF9", alpha(highlight, dark ? 0.14 : 0.08))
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
