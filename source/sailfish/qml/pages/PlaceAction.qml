// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

BackgroundItem {
    id: action

    property string icon
    property alias text: label.text

    height: Math.max(Theme.itemSizeSmall, iconColumn.implicitHeight + 2 * Theme.paddingSmall)
    opacity: enabled ? 1.0 : Theme.opacityLow

    Column {
        id: iconColumn
        anchors.centerIn: parent
        width: parent.width

        Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            source: action.icon
            width: Theme.iconSizeSmallPlus
            height: width
            sourceSize: Qt.size(width, height)
            // The route icons are single color bitmaps.
            color: Style.ink(Theme.colorScheme===Theme.LightOnDark)
            highlighted: action.highlighted
        }
        Label {
            id: label
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: Theme.fontSizeExtraSmall
            truncationMode: TruncationMode.Fade
            highlighted: action.highlighted
        }
    }
}
