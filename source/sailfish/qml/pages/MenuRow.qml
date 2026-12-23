// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

ListItem {
    id: row

    property string icon
    property string text
    // Full color icons, such as the categories, would otherwise be tinted to a light gray glyph on a gray circle.
    property bool monochrome: true
    property bool compact: false

    width: parent.width
    contentHeight: Math.max(compact ? Theme.itemSizeSmall : Theme.itemSizeMedium,
                            rowLabel.implicitHeight + 2 * Theme.paddingSmall)
    opacity: enabled ? 1.0 : Theme.opacityLow

    Icon {
        id: rowIcon
        anchors {
            left: parent.left
            leftMargin: Theme.horizontalPageMargin
            verticalCenter: parent.verticalCenter
        }
        source: row.monochrome ? row.icon : ""
        // Theme icons already have this size; SVG files would otherwise render at their nominal size.
        width: row.compact ? Theme.iconSizeSmallPlus : Theme.iconSizeMedium
        height: width
        sourceSize: Qt.size(width, height)
        color: Style.ink(Theme.colorScheme===Theme.LightOnDark)
        highlighted: row.highlighted
    }
    Image {
        anchors.fill: rowIcon
        source: row.monochrome ? "" : row.icon
        sourceSize: Qt.size(width, height)
        fillMode: Image.PreserveAspectFit
        visible: !row.monochrome
    }

    Label {
        id: rowLabel
        anchors {
            left: rowIcon.right
            leftMargin: Theme.paddingLarge
            right: parent.right
            rightMargin: Theme.horizontalPageMargin
            verticalCenter: parent.verticalCenter
        }
        text: row.text
        font.pixelSize: Style.bodySize()
        truncationMode: TruncationMode.Fade
        highlighted: row.highlighted
    }
}
