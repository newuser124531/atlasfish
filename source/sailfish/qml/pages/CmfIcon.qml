import QtQuick 2.6
import Sailfish.Silica 1.0
// Use Silica icons for app actions. Bundled artwork covers map and navigation symbols.
Item {
    id: glyph
    property string name: ""
    property bool selected: false
    property bool dark: Theme.colorScheme===Theme.LightOnDark
    width: Theme.iconSizeMedium
    height: width
    readonly property int status: themedIcon.status === Image.Ready ? themedIcon.status : fallback.status
    readonly property var nativeNames: ({
        "search": "search", "close": "clear", "home": "home", "star": "favorite",
        "share": "share", "menu": "menu", "clock": "time", "options": "setting",
        "download": "downloads", "edit": "edit", "plus": "add", "minus": "remove",
        "car": "car", "train": "train", "location": "location"
    })
    readonly property var customNames: ["walk", "bike", "ruler"]

    Icon {
        id: themedIcon
        anchors.fill: parent
        visible: status === Image.Ready
        source: {
            if (glyph.customNames.indexOf(glyph.name) >= 0)
                return Qt.resolvedUrl("glyphs/" + glyph.name + ".svg")
            var nativeName = glyph.nativeNames[glyph.name]
            return nativeName ? "image://theme/icon-m-" + nativeName : ""
        }
        sourceSize: Qt.size(width, height)
        color: glyph.selected ? Theme.highlightColor : Theme.primaryColor
        highlighted: false
    }

    Image {
        id: fallback
        anchors.fill: parent
        visible: !themedIcon.visible
        source: themedIcon.status !== Image.Ready && glyph.name ? Qt.resolvedUrl("cmf-icons/" + glyph.name
                + (glyph.selected ? "-selected" : "") + (glyph.dark ? "-dark" : "-light") + ".png") : ""
        fillMode: Image.PreserveAspectFit
        mipmap: true
    }
}
