// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

ListItem {

    id: slot

    property string icon
    property alias text: label.text
    property bool empty
    property bool accent

    width: parent.width
    contentHeight: Theme.itemSizeSmall

    // Not Icon: it would paint the multi-colored route point markers in a single color.
    HighlightImage {
        id: slotIcon
        anchors {
            left: parent.left
            leftMargin: Theme.paddingLarge
            verticalCenter: parent.verticalCenter
        }
        width: Theme.iconSizeSmallPlus
        height: width
        sourceSize: Qt.size(width, height)
        source: slot.icon
        opacity: slot.empty ? Theme.opacityHigh : 1.0
        highlighted: slot.accent || slot.highlighted
    }
    Label {
        id: label
        anchors {
            left: slotIcon.right
            leftMargin: Theme.paddingLarge
            right: parent.right
            rightMargin: Theme.paddingLarge
            verticalCenter: parent.verticalCenter
        }
        font.weight: Font.Medium
        font.pixelSize: Theme.fontSizeSmall
        truncationMode: TruncationMode.Fade
        color: slot.accent || slot.highlighted ? Style.accent(Theme.colorScheme===Theme.LightOnDark)
                                               : slot.empty ? Style.muted(Theme.colorScheme===Theme.LightOnDark) : Style.ink(Theme.colorScheme===Theme.LightOnDark)
    }
}
