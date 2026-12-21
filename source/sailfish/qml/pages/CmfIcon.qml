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
    readonly property int status: nativeIcon.status === Image.Ready ? nativeIcon.status : fallback.status
    readonly property var nativeNames: ({
        "search": "search", "close": "clear", "home": "home", "star": "favorite",
        "share": "share", "menu": "menu", "clock": "time", "options": "setting",
        "download": "downloads", "edit": "edit", "plus": "add", "minus": "remove"
    })

    Icon {
        id: nativeIcon
        anchors.fill: parent
        visible: status === Image.Ready
        source: glyph.nativeNames[glyph.name] ? "image://theme/icon-m-" + glyph.nativeNames[glyph.name] : ""
        color: glyph.selected ? Theme.highlightColor : Theme.primaryColor
        highlighted: false
    }

    Image {
        id: fallback
        anchors.fill: parent
        visible: !nativeIcon.visible
        source: nativeIcon.status !== Image.Ready && glyph.name ? Qt.resolvedUrl("cmf-icons/" + glyph.name
                + (glyph.selected ? "-selected" : "") + (glyph.dark ? "-dark" : "-light") + ".png") : ""
        fillMode: Image.PreserveAspectFit
        mipmap: true
    }
}
