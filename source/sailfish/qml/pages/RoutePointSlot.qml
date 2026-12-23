// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

ListItem {
    id: slot

    property string icon
    property bool preserveIconColors: false
    property alias text: label.text
    property bool empty
    property bool accent

    width: parent.width
    contentHeight: Theme.itemSizeSmall

    Icon {
        id: slotIcon
        anchors {
            left: parent.left
            leftMargin: Theme.paddingLarge
            verticalCenter: parent.verticalCenter
        }
        width: Theme.iconSizeSmallPlus
        height: width
        sourceSize: Qt.size(width, height)
        source: slot.preserveIconColors ? "" : slot.icon
        opacity: slot.empty ? Theme.opacityHigh : 1.0
        visible: !slot.preserveIconColors
        color: Style.ink(Theme.colorScheme === Theme.LightOnDark)
        highlighted: slot.accent || slot.highlighted
    }
    HighlightImage {
        anchors.fill: slotIcon
        sourceSize: Qt.size(width, height)
        source: slot.preserveIconColors ? slot.icon : ""
        visible: slot.preserveIconColors
        highlighted: slot.accent || slot.highlighted
        opacity: slotIcon.opacity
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
        font.pixelSize: Style.detailSize()
        truncationMode: TruncationMode.Fade
        color: slot.accent || slot.highlighted ? Style.accent(Theme.colorScheme===Theme.LightOnDark)
                                               : slot.empty ? Style.muted(Theme.colorScheme===Theme.LightOnDark) : Style.ink(Theme.colorScheme===Theme.LightOnDark)
    }
}
