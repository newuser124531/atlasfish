// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as SailNavStyle

// The default glass background is too transparent over the map, so it is layered over an opaque base.
DockedPanel {

    default property alias content: contentColumn.data
    property alias spacing: contentColumn.spacing
    // Closes on a press outside, as modal does, but without modal's dimming of the whole window over the map.
    property bool closesOnPressOutside
    // A title with a close button, for the panels opened by a button.
    property string title
    // The content can be swiped sideways, like a notification; swipedAway() tells that it went far enough.
    property bool swipeable
    signal swipedAway()
    // For the panels that show by themselves, e.g. while a place is selected; the others set open.
    property bool shouldShow
    // A swipe down makes it compact while it should show, as on iOS and Android, instead of closing it.
    property bool showHandle: true
    property bool compactable
    property bool compact
    // The RouteTopBar's height, which the panel leaves free.
    property real topBarHeight
    // In landscape the sheet takes the left half, so the map stays visible beside it rather than above it.
    readonly property bool landscape: parent.width > parent.height
    // The map space the sheet covers from the bottom; none beside it in landscape.
    readonly property real bottomInset: landscape ? 0 : visibleSize
    // The map space the sheet covers from the left edge in landscape.
    readonly property real leftInset: landscape && visibleSize > 0 ? width : 0

    width: landscape ? Math.round(parent.width / 2) : parent.width
    height: panelColumn.height + Theme.paddingLarge
    dock: Dock.Bottom
    modal: false
    onShouldShowChanged: open = shouldShow
    onOpenChanged: {
        if (!open && shouldShow && compactable) {
            compact = true
            reopenTimer.restart()
        }
    }
    Component.onCompleted: if (shouldShow) open = true

    // Silica is still moving the panel out after a swipe down, and ignores an open set at once.
    Timer {
        id: reopenTimer
        interval: 1
        onTriggered: open = shouldShow
    }

    background: Item {
        opacity: 1 - swipeArea.progress

        Rectangle {
            anchors.fill: parent
            radius: Theme.paddingLarge
            color: SailNavStyle.surface(Theme.colorScheme === Theme.LightOnDark)
            border.width: 1
            border.color: SailNavStyle.outline(Theme.colorScheme === Theme.LightOnDark)
        }
        Rectangle {
            visible:showHandle
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: Theme.paddingSmall / 2
            width: Theme.itemSizeSmall / 2
            height: Math.max(3, Theme.paddingSmall / 3)
            radius: height / 2
            color: SailNavStyle.outline(Theme.colorScheme === Theme.LightOnDark)
        }
    }

    InverseMouseArea {
        anchors.fill: parent
        enabled: closesOnPressOutside && open
        stealPress: true
        onPressedOutside: open = false
    }

    // Only sideways: a swipe down is the panel's own, it closes the panel.
    Flickable {
        id: swipeArea

        // 0 at rest, 1 when moved by its full width.
        readonly property real progress: Math.min(Math.abs(contentX) / width, 1)

        width: parent.width
        height: panelColumn.height
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.paddingLarge
        interactive: swipeable
        flickableDirection: Flickable.HorizontalFlick
        contentWidth: width
        contentHeight: height
        // The content follows the finger past its bounds, at half the speed, and springs back on release.
        boundsBehavior: Flickable.DragOverBounds
        opacity: 1 - progress
        // A quarter of the width is half of it for the finger.
        onDraggingChanged: if (!dragging && progress > 0.25) swipedAway()

        Column {
            id: panelColumn
            width: parent.width
            spacing: contentColumn.spacing

            Item {
                visible: title !== ""
                width: parent.width
                height: closeButton.height

                Label {
                    anchors {
                        left: parent.left
                        leftMargin: Theme.horizontalPageMargin
                        right: closeButton.left
                        verticalCenter: parent.verticalCenter
                    }
                    text: title
                    color: SailNavStyle.ink(Theme.colorScheme === Theme.LightOnDark)
                    font.pixelSize: SailNavStyle.titleSize()
                    truncationMode: TruncationMode.Fade
                }
                IconButton {
                    id: closeButton
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.paddingMedium
                    icon.source: "image://theme/icon-m-cancel"
                    onClicked: open = false
                }
            }
            Column {
                id: contentColumn
                width: parent.width
                spacing: Theme.paddingLarge
            }
        }
    }
}
