import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as SailNavStyle

Row {
    id: toolbar
    property bool portrait
    property real margin
    property int updateCount
    property bool recording
    readonly property real inset: margin * (portrait ? 2 : 1)
    signal personalPlacesRequested()
    signal bookmarksRequested()
    signal shareRequested()
    signal shareHeld()
    signal settingsRequested()

    // Use x so rotating does not need to switch between incompatible anchors.
    x: portrait ? (parent.width - width) / 2 : inset
    spacing: Math.max(Theme.paddingSmall,
                      (Math.min(parent.width, 6 * menuButton.width) - 2 * inset - 4 * menuButton.width) / 3)

    MapButton {
        square: true
        source: Qt.resolvedUrl("cmf-icons/home.svg")
        description: appInfo.localized("cmf_ui_31")
        onClicked: toolbar.personalPlacesRequested()
    }
    MapButton {
        square: true
        source: Qt.resolvedUrl("cmf-icons/star.svg")
        description: appInfo.localized("bookmarks")
        onClicked: toolbar.bookmarksRequested()
    }
    MapButton {
        square:true
        source:Qt.resolvedUrl("cmf-icons/share.svg")
        description:appInfo.localized("cmf_ui_52")
        onClicked:toolbar.shareRequested()
        onHeld: toolbar.shareHeld()
    }
    MapButton {
        id: menuButton
        square: true
        source: Qt.resolvedUrl("cmf-icons/menu.svg")
        description: appInfo.localized("menu")
        onClicked: toolbar.settingsRequested()

        // Map updates are waiting; without them a dot tells of a recording.
        // Placed like the Material badge with the offsets of MapButtonsController, relative to the button.
        Rectangle {
            // Not badgeLabel.visible: a child of a hidden item is never visible.
            readonly property bool counted: toolbar.updateCount > 0

            visible: counted || toolbar.recording
            x: parent.width * 35 / 48 - width / 2
            y: parent.height * 9 / 48 - height / 2
            width: counted ? Math.max(height, badgeLabel.implicitWidth + Theme.paddingMedium) : height
            height: counted ? parent.height / 3 : parent.height / 8
            radius: height / 2
            color: SailNavStyle.selected(Theme.colorScheme===Theme.LightOnDark)

            Label {
                id: badgeLabel
                visible: parent.counted
                anchors.centerIn: parent
                text: toolbar.updateCount
                font.pixelSize: SailNavStyle.detailSize()
                font.bold: true
            }
        }
    }
}
