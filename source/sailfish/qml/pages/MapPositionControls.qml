import QtQuick 2.6
import Sailfish.Silica 1.0
import app.atlasfish 1.0

// Keep the column's unshifted geometry stable while map sheets move it upwards.
Column {
    id: controls
    property QtObject mapItem
    property real margin
    property real viewportHeight
    property real topControlsBottom
    property real bottomPanelsSize
    property bool onlineTransit
    property bool portrait
    property bool showZoom
    property bool showVoice
    readonly property alias buttonSize: myPositionButton.size
    readonly property alias androidDp: myPositionButton.androidDp
    readonly property alias positionWidth: positionButtons.width
    signal voiceSettingsRequested()

    spacing: controls.margin
    transform: Translate {
        id: rightButtonsShift
        y: controls.onlineTransit ? 0 : -Math.max(0, controls.bottomPanelsSize - (controls.viewportHeight - controls.y - controls.height)
                        + controls.margin)
    }

    // Buttons pushed above the top controls are hidden. Only faded out, so that the
    // column keeps its layout.
    function fits(button) {
        return y + button.y + rightButtonsShift.y >= controls.topControlsBottom + controls.margin
    }

    MapButton {
        id: zoomInButton
        anchors.right: parent.right
        visible: controls.showZoom
        enabled: controls.fits(zoomInButton)
        opacity: enabled ? 1.0 : 0.0
        source: Qt.resolvedUrl("cmf-icons/plus.svg")
        description: appInfo.localized("zoom_in")
        onClicked: controls.mapItem.zoomIn()
    }
    MapButton {
        id: zoomOutButton
        anchors.right: parent.right
        visible: controls.showZoom
        enabled: controls.fits(zoomOutButton)
        opacity: enabled ? 1.0 : 0.0
        source: Qt.resolvedUrl("cmf-icons/minus.svg")
        description: appInfo.localized("zoom_out")
        onClicked: controls.mapItem.zoomOut()
    }
    // A wider gap between the zoom buttons and my position in portrait.
    Item {
        visible: zoomOutButton.visible && controls.portrait
        width: 1
        height: Theme.paddingLarge
    }
    Row {
        id: positionButtons
        anchors.right: parent.right
        spacing: Theme.paddingSmall
        enabled: controls.fits(positionButtons)
        opacity: enabled ? 1.0 : 0.0
        NavigationVoiceButton {
            size: Theme.itemSizeSmall
            anchors.verticalCenter: parent.verticalCenter
            visible: controls.showVoice
            routing: controls.mapItem.routing
            onSettingsRequested: controls.voiceSettingsRequested()
        }

        MapButton {
            id: myPositionButton
            readonly property var positionIcons: [
                "image://theme/icon-m-whereami",
                "image://theme/icon-m-browser-location",
                "image://theme/icon-m-whereami",
                Qt.resolvedUrl("glyphs/location-follow.svg"),
                Qt.resolvedUrl("glyphs/location-rotate.svg")
            ]
            description: appInfo.localized("core_my_position")
            source: positionIcons[controls.mapItem.myPositionMode] || positionIcons[0]
            crossedOut: controls.mapItem.myPositionMode === MapItem.NotFollowNoPosition
            highlighted: controls.mapItem.myPositionMode === MapItem.Follow || controls.mapItem.myPositionMode === MapItem.FollowAndRotate
            busy: controls.mapItem.myPositionMode === MapItem.PendingPosition && !controls.mapItem.locationUnavailable
            onClicked: controls.mapItem.switchMyPositionMode()
        }
    }
}
