// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

// A button over the map, sized like other Silica touch targets.
Rectangle {
    id: button

    // One Android dp, for the navigation and downloader layouts that keep the Android sizes: 2.625 px at
    // 420 dpi, where the Silica pixel ratio is 1.5.
    readonly property real androidDp: Theme.pixelRatio * 2.625 / 1.5
    property real size: Theme.itemSizeSmall
    property string source
    // The accessible name.
    property string description
    property bool highlighted
    // False for full color icons, which the theme color would turn into a light gray blob.
    property bool monochrome: true
    property bool crossedOut: false
    // A rounded square instead of a circle, for the buttons along the bottom edge.
    property bool square
    property bool flat
    property alias busy: busyIndicator.running
    signal clicked()

    width: size
    height: size
    radius: square ? Math.min(width / 2, Theme.paddingLarge) : width / 2
    color: flat ? "transparent" : Style.surface(Theme.colorScheme === Theme.LightOnDark)
    opacity: enabled ? 1.0 : Theme.opacityLow
    activeFocusOnTab: enabled
    Accessible.name: description
    Accessible.role: Accessible.Button
    Accessible.onPressAction: if (enabled) clicked()
    Keys.onReturnPressed: if (enabled) clicked()
    Keys.onEnterPressed: if (enabled) clicked()
    Keys.onSpacePressed: if (enabled) clicked()

    readonly property var iconMatch: /cmf-icons\/([a-z0-9-]+)\.svg$/.exec(source)
    readonly property real glyphSize: Math.min(Theme.iconSizeMedium, Math.max(0, size - 2 * Theme.paddingSmall))
    signal held()
    Rectangle {
        anchors.fill:parent; radius:parent.radius
        visible:tap.pressed || button.activeFocus
        color:Style.selected(Theme.colorScheme===Theme.LightOnDark)
    }
    CmfIcon {
        id: fallbackIcon
        anchors.centerIn:parent
        visible:button.monochrome && !!button.iconMatch && status === Image.Ready
        name:button.monochrome && button.iconMatch ? button.iconMatch[1] : ""
        selected:button.highlighted || tap.pressed
        width:button.glyphSize; height:width
    }
    Icon {
        anchors.centerIn:parent
        visible:button.monochrome && (!button.iconMatch || fallbackIcon.status === Image.Error)
        width:button.glyphSize; height:width
        source:visible?button.source:""
        sourceSize:Qt.size(width,height)
        color:button.highlighted?Style.accent(Theme.colorScheme===Theme.LightOnDark):Style.ink(Theme.colorScheme===Theme.LightOnDark)
        highlighted:false
    }
    Image {
        anchors.centerIn: parent
        width: button.glyphSize
        height: width
        sourceSize: Qt.size(width, height)
        fillMode: Image.PreserveAspectFit
        source: button.monochrome ? "" : button.source
        visible: !button.monochrome
    }
    Rectangle {
        anchors.centerIn: parent
        width: button.glyphSize * .68
        height: Math.max(3, button.glyphSize * .095)
        radius: height / 2
        rotation: 45
        color: button.color
        visible: button.crossedOut
        Rectangle {
            anchors.centerIn: parent
            width: parent.width
            height: Math.max(1, button.glyphSize * .035)
            radius: height / 2
            color: Style.ink(Theme.colorScheme === Theme.LightOnDark)
        }
    }
    MouseArea {
        id:tap; anchors.fill:parent
        onClicked:button.clicked()
        onPressAndHold:button.held()
    }
    BusyIndicator {
        id:busyIndicator
        anchors.right:parent.right; anchors.top:parent.top
        size:BusyIndicatorSize.ExtraSmall
        running:false
    }
}
