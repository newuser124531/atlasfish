// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import app.atlasfish 1.0
import "SailNavStyle.js" as SailNavStyle

// A compact readout with direct route actions and an optional row of additional controls.
Item {
    id: panel

    property var navigation: ({})
    property bool locationAvailable: true
    // MapItem.routing.
    property QtObject routing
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

    function measurement(value, unit) {
        if (value === undefined || value === "")
            return "—"
        return String(value) + (unit ? "\u00a0" + unit : "")
    }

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

    Column {
        id: column
        width: parent.width
        topPadding: Theme.paddingSmall / 2
        spacing: Theme.paddingSmall / 2

        Item {
            width: parent.width
            height: Math.max(Theme.itemSizeSmall, timeReadout.height, menuButton.height)

            Row {
                id: readouts
                anchors {
                    left: parent.left
                    leftMargin: Theme.paddingSmall
                    right: menuButton.left
                    verticalCenter: parent.verticalCenter
                }
                spacing: Theme.paddingSmall / 2
                readonly property real cellWidth: Math.max(0, (width - 2 * spacing) / 3)
                height: parent.height

                Rectangle {
                    id: speedCell
                    readonly property bool cameraAlert: panel.locationAvailable && !!navigation.speedCamLimitExceeded
                    width: readouts.cellWidth
                    height: parent.height
                    radius: Theme.paddingSmall
                    color: cameraAlert ? "#f51e30" : "transparent"

                    Label {
                        anchors.centerIn: parent
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        textFormat: Text.PlainText
                        text: panel.locationAvailable ? panel.measurement(navigation.speed, navigation.speedUnits) : "—"
                        color: speedCell.cameraAlert ? SailNavStyle.contrastInk(speedCell.color)
                               : panel.locationAvailable && navigation.speedLimitExceeded ? Theme.errorColor
                               : SailNavStyle.contrastInk(panel.surfaceColor)
                        font.pixelSize: SailNavStyle.bodySize()
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: Theme.fontSizeExtraSmall
                        elide: Text.ElideRight
                    }
                }

                Column {
                    id: timeReadout
                    width: readouts.cellWidth
                    anchors.verticalCenter: parent.verticalCenter
                    Label {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        textFormat: Text.PlainText
                        text: (navigation.hoursLeft > 0 ? panel.measurement(navigation.hoursLeft, navigation.hourUnits) + " " : "")
                              + panel.measurement(navigation.minutesLeft, navigation.minuteUnits)
                        color: panel.timeColor
                        font.pixelSize: SailNavStyle.bodySize()
                        font.weight: Font.Medium
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: Theme.fontSizeExtraSmall
                        elide: Text.ElideRight
                    }
                    Label {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        visible: !!text
                        text: navigation.arrival || ""
                        color: Theme.secondaryColor
                        font.pixelSize: SailNavStyle.detailSize()
                        elide: Text.ElideRight
                    }
                }

                Label {
                    width: readouts.cellWidth
                    anchors.verticalCenter: parent.verticalCenter
                    horizontalAlignment: Text.AlignHCenter
                    textFormat: Text.PlainText
                    text: navigation.areaRemaining || panel.measurement(navigation.distanceLeftValue, navigation.distanceLeftUnits)
                    color: SailNavStyle.contrastInk(panel.surfaceColor)
                    font.pixelSize: SailNavStyle.bodySize()
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: Theme.fontSizeExtraSmall
                    elide: Text.ElideRight
                }
            }

            IconButton {
                id: menuButton
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                icon.source: panel.expanded ? "image://theme/icon-m-down" : "image://theme/icon-m-menu"
                Accessible.name: appInfo.localized("menu")
                onClicked: panel.expanded = !panel.expanded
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
                visible: panel.routing.routerType === Routing.Vehicle || panel.routing.drivingSteps.length > 0
                enabled: panel.routing.drivingSteps.length > 0
                height: Math.max(implicitHeight, stopButton.implicitHeight)
                width: (parent.width - parent.spacing) / 2
                compact: true
                primary: false
                text: appInfo.localized("cmf_driving_overview")
                onClicked: panel.overviewClicked()
            }
            SailNavAction {
                id: stopButton
                height: overviewButton.visible ? overviewButton.height : implicitHeight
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
                icon.source: panel.recording ? "" : "glyphs/track-record.svg"
                icon.sourceSize: Qt.size(Theme.iconSizeMedium, Theme.iconSizeMedium)
                Accessible.name: appInfo.localized(panel.recording ? "stop_track_recording" : "start_track_recording")
                onClicked: panel.recordClicked()
                Image {
                    anchors.centerIn: parent
                    width: Theme.iconSizeMedium
                    height: width
                    sourceSize: Qt.size(width, height)
                    visible: panel.recording
                    source: visible ? "image://theme/icon-cover-record" : ""
                }
            }
        }
    }
}
