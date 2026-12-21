// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as SailNavStyle

// As on CoMaps iOS: the numbers with a menu button, which expands the panel to the actions. A swipe up
// expands it too, a swipe down collapses it.
Item {
    id: panel

    property var navigation
    property bool locationAvailable: true
    // MapItem.routing.
    property QtObject routing
    // MapButton.androidDp.
    property real androidDp
    property bool recording
    property bool expanded
    readonly property color surfaceColor: SailNavStyle.ambienceSurface(Theme.colorScheme === Theme.LightOnDark, Theme.highlightColor)
    readonly property color timeColor: SailNavStyle.ambienceInk(Theme.highlightColor, surfaceColor)
    signal stopClicked()
    signal settingsClicked()
    signal voiceSettingsClicked()
    signal overviewClicked()
    signal recordClicked()
    signal originChangeRequested()
    signal destinationChangeRequested()
    signal swapRequested()

    property alias radius: background.radius

    height: column.height + Theme.paddingSmall
    // Collapsed again for the next navigation.
    onVisibleChanged: expanded = false

    Rectangle {
        id: background
        anchors.fill: parent
        color: panel.surfaceColor
    }

    MouseArea {
        property real pressY

        anchors.fill: parent
        onPressed: pressY = mouse.y
        onReleased: {
            if (mouse.y < pressY - Theme.itemSizeSmall)
                panel.expanded = true
            else if (mouse.y > pressY + Theme.itemSizeSmall)
                panel.expanded = false
        }
    }

    // Outside the column, beside the numbers.
    IconButton {
        id: menuButton
        anchors.right: parent.right
        y: column.topPadding + (numbers.height - height) / 2
        icon.source: panel.expanded ? "image://theme/icon-m-down" : "image://theme/icon-m-menu"
        Accessible.name: appInfo.localized("menu")
        onClicked: panel.expanded = !panel.expanded
    }

    Column {
        id: column
        width: parent.width
        topPadding: Theme.paddingSmall

        // As layout_nav_bottom_numbers: speed, time and distance columns of at least nav_numbers_side_min_width,
        // with the free space split 0.5 : 1.25 : 1.25 : 0.5 around them.
        Row {
            id: numbers
            readonly property real columnWidth: 90 * panel.androidDp
            readonly property real freeWidth: Math.max(0, parent.width - menuButton.width - speedView.width
                                                          - timeColumn.width - distanceNumber.width)

            x: freeWidth * 0.5 / 3.5
            width: parent.width - x - menuButton.width
            height: Math.max(Theme.itemSizeMedium, speedNumber.implicitHeight, timeColumn.implicitHeight, distanceNumber.implicitHeight)
            spacing: freeWidth * 1.25 / 3.5

            // Red over the speed limit, and red behind it over a speed camera limit.
            Rectangle {
                id: speedView
                readonly property bool camAlert: panel.locationAvailable && !!navigation.speedCamLimitExceeded

                width: Math.max(numbers.columnWidth, speedNumber.width + 2 * Theme.paddingSmall)
                height: parent.height
                radius: Theme.paddingSmall
                color: camAlert ? "#f51e30" : "transparent"

                NavigationNumber {
                    id: speedNumber
                    anchors.horizontalCenter: parent.horizontalCenter
                    value: panel.locationAvailable ? navigation.speed || "" : "—"
                    units: navigation.speedUnits || ""
                    valueColor: speedView.camAlert ? Theme.lightPrimaryColor
                              : panel.locationAvailable && navigation.speedLimitExceeded ? "#f51e30" : Theme.primaryColor
                    unitsColor: speedView.camAlert ? Theme.lightPrimaryColor : Theme.secondaryColor
                }
            }
            Column {
                id: timeColumn
                width: Math.max(numbers.columnWidth, implicitWidth)
                anchors.verticalCenter: parent.verticalCenter

                Row {
                    anchors.horizontalCenter: parent.horizontalCenter

                    Label {
                        id: hoursLabel
                        visible: (navigation.hoursLeft || 0) > 0
                        text: navigation.hoursLeft || ""
                        color: panel.timeColor
                        font.pixelSize: Theme.fontSizeLarge
                        font.weight: Font.Medium
                    }
                    Label {
                        visible: (navigation.hoursLeft || 0) > 0
                        anchors.baseline: hoursLabel.baseline
                        text: (navigation.hourUnits || "") + " "
                        color: panel.timeColor
                    }
                    Label {
                        id: minutesLabel
                        text: navigation.minutesLeft !== undefined ? navigation.minutesLeft : ""
                        color: panel.timeColor
                        font.pixelSize: Theme.fontSizeLarge
                        font.weight: Font.Medium
                    }
                    Label {
                        anchors.baseline: minutesLabel.baseline
                        text: navigation.minuteUnits || ""
                        color: panel.timeColor
                    }
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: navigation.arrival || ""
                    color: SailNavStyle.muted(Theme.colorScheme === Theme.LightOnDark)
                    font.pixelSize: Theme.fontSizeExtraSmall
                }
            }
            NavigationNumber {
                id: distanceNumber
                width: Math.max(numbers.columnWidth, implicitWidth)
                value: navigation.distanceLeftValue || ""
                units: navigation.distanceLeftUnits || ""
            }
        }

        Rectangle {
            width: parent.width
            height: Theme.paddingSmall / 2
            color: Theme.rgba(Theme.primaryColor, 0.2)

            Rectangle {
                width: parent.width * (navigation.progress || 0)
                height: parent.height
                color: panel.timeColor
            }
        }

        Row {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            spacing: Theme.paddingSmall
            SailNavAction {
                id: overviewButton
                visible: panel.routing.drivingSteps.length > 0
                width: (parent.width - parent.spacing) / 2
                compact: true
                primary: false
                text: appInfo.localized("cmf_driving_overview")
                onClicked: panel.overviewClicked()
            }
            SailNavAction {
                width: overviewButton.visible ? overviewButton.width : parent.width
                compact: true
                primary: false
                destructive: true
                text: appInfo.localized("navigation_stop_button")
                onClicked: panel.stopClicked()
            }
        }

        Row {
            x:Theme.horizontalPageMargin
            width:parent.width-2*x
            spacing:Theme.paddingSmall
            visible:panel.expanded
            SailNavAction { width:(parent.width-parent.spacing)/2; primary:false; compact:true; text:appInfo.localized("change_start_location"); onClicked:panel.originChangeRequested() }
            SailNavAction { width:(parent.width-parent.spacing)/2; primary:false; compact:true; text:appInfo.localized("change_destination"); onClicked:panel.destinationChangeRequested() }
        }

        // The actions, from the right as on iOS.
        SailNavAction {
            x:Theme.horizontalPageMargin; width:parent.width-2*x
            visible:panel.expanded; primary:false; compact:true
            text:appInfo.localized("cmf_swap_endpoints_label")
            Accessible.name:appInfo.localized("cmf_swap_endpoints")
            enabled:panel.routing.canReverse
            onClicked:panel.swapRequested()
        }
        Row {
            visible: panel.expanded
            anchors.right: parent.right
            anchors.rightMargin: Theme.horizontalPageMargin
            height: Theme.itemSizeSmall
            spacing: Theme.paddingLarge

            NavigationVoiceButton {
                routing: panel.routing
                flat: true
                size: Theme.itemSizeSmall
                anchors.verticalCenter: parent.verticalCenter
                onSettingsRequested: panel.voiceSettingsClicked()
            }
            IconButton {
                anchors.verticalCenter: parent.verticalCenter
                icon.source: "image://theme/icon-m-setting"
                Accessible.name: appInfo.localized("settings")
                onClicked: panel.settingsClicked()
            }
            IconButton {
                anchors.verticalCenter: parent.verticalCenter
                icon.source: panel.recording ? "../../icons/menu/ic_track_recording_on.svg"
                                             : "../../icons/menu/ic_track_recording_off.svg"
                icon.sourceSize: Qt.size(Theme.iconSizeMedium, Theme.iconSizeMedium)
                Accessible.name: appInfo.localized(panel.recording ? "stop_track_recording" : "start_track_recording")
                onClicked: panel.recordClicked()
            }
        }
    }
}
