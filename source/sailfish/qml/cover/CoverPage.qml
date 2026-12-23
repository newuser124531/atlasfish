// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "../pages/SailNavStyle.js" as Style

CoverBackground {
    id: cover

    property Item mapPage
    readonly property QtObject map: mapPage ? mapPage.mapItem : null
    readonly property QtObject routing: map ? map.routing : null
    readonly property bool turnReady: !!map && !map.locationLost && !routing.navigation.planned
                                      && map.transitPosition.accuracy <= 100
    readonly property var areaStep: routing && routing.navigation.planned && !map.locationUnavailable
        ? routing.drivingSteps[routing.navigation.areaStep !== undefined
                               ? routing.navigation.areaStep : Math.max(0, routing.nextDrivingStep)] || ({})
        : ({})
    readonly property var navigation: routing && turnReady ? routing.navigation : ({})
    readonly property var position: map ? map.positionInfo : ({})
    readonly property string mode: !map ? "idle"
        : routing.navigating ? "navigation"
        : map.trackRecording ? "recording"
        : downloads.inProgress && downloads.downloadingName !== "" ? "download"
        : routing.built ? "route"
        : "idle"

    signal activateRequested()

    // The map as it was when the app was left; a turn needs the cover's full attention while navigating.
    Image {
        id: mapSnapshot
        anchors.fill: parent
        visible: cover.mode !== "navigation" && status === Image.Ready
        source: mapPage && mapPage.coverSnapshot ? mapPage.coverSnapshot.url : ""
        fillMode: Image.PreserveAspectCrop
    }
    // Shades the top, behind the text, and the bottom, behind the cover action, so both stay readable.
    Rectangle {
        anchors.fill: parent
        visible: mapSnapshot.visible
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.rgba(Theme.overlayBackgroundColor, 0.8) }
            GradientStop { position: 0.45; color: "transparent" }
            GradientStop { position: 0.75; color: "transparent" }
            GradientStop { position: 1.0; color: Theme.rgba(Theme.overlayBackgroundColor, 0.8) }
        }
    }

    Row {
        id: header
        x: Theme.paddingLarge
        y: Theme.paddingMedium
        spacing: Theme.paddingSmall

        Image {
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.iconSizeSmall
            height: width
            sourceSize: Qt.size(width, height)
            source: "../../icons/branding/atlasfish.png"
        }
        Label {
            anchors.verticalCenter: parent.verticalCenter
            text: "AtlasFish"
            font.pixelSize: Style.detailSize()
            color: Theme.secondaryColor
        }
    }

    Column {
        anchors {
            top: header.bottom
            topMargin: Theme.paddingMedium
            left: parent.left
            leftMargin: Theme.paddingLarge
            right: parent.right
            rightMargin: Theme.paddingLarge
        }
        spacing: Theme.paddingSmall

        Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: cover.mode === "navigation" && !!navigation.turnIcon && !map.locationLost
            width: Theme.iconSizeLarge
            height: width
            sourceSize: Qt.size(width, height)
            source: navigation.turnIcon ? "../../icons/navigation/" + navigation.turnIcon : ""
            color: Theme.primaryColor
        }
        Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: cover.mode === "download"
            width: Theme.iconSizeLarge
            height: width
            sourceSize: Qt.size(width, height)
            source: "image://theme/icon-m-cloud-download"
            color: Theme.primaryColor
        }
        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: cover.mode === "recording"
            width: Theme.iconSizeLarge
            height: width
            sourceSize: Qt.size(width, height)
            source: "image://theme/icon-cover-record"
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            visible: text !== ""
            text: {
                switch (cover.mode) {
                case "navigation": return map.locationLost
                    ? appInfo.localized(map.locationUnavailable ? "current_location_unknown_error_title" : "cmf_ui_83")
                    : cover.turnReady ? navigation.distanceToTurn || "" : appInfo.localized("cmf_location_approximate_label")
                case "recording": return appInfo.localized("track_recording_title")
                case "download": return Math.round(downloads.downloadingProgress * 100) + "%"
                case "route": return routing.summary
                default: return position.address || ""
                }
            }
            font.pixelSize: cover.mode === "idle" || cover.mode === "route" ? Style.bodySize() : Style.titleSize()
            font.bold: cover.mode === "navigation" || cover.mode === "download"
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            visible: text !== ""
            text: {
                switch (cover.mode) {
                case "navigation": return areaStep.destination ? appInfo.localized("destination")
                        : areaStep.instruction || areaStep.street || navigation.street || ""
                case "recording": return map.recordingSummary
                case "download": return downloads.downloadingName
                case "route":
                    var points = routing.points
                    return points.length > 0 ? "→ " + points[points.length - 1].title : ""
                default: return position.coordinates || ""
                }
            }
            font.pixelSize: Style.detailSize()
            color: Theme.secondaryColor
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: cover.mode === "navigation" && !!navigation.arrival
            spacing: Theme.paddingSmall / 2

            Image {
                source: "../../icons/routing/route_finish.png"
                width: Theme.iconSizeSmall
                height: width
                anchors.verticalCenter: parent.verticalCenter
                fillMode: Image.PreserveAspectFit
            }

            Label {
                text: navigation.arrival || ""
                font.pixelSize: Style.detailSize()
                color: Theme.secondaryHighlightColor
                anchors.verticalCenter: parent.verticalCenter
            }
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            visible: cover.mode === "idle" && text !== ""
            text: cover.mode === "idle"
                  ? [position.altitude, position.speed].filter(function(part) { return !!part }).join("   ")
                  : ""
            font.pixelSize: Style.detailSize()
            color: Theme.secondaryHighlightColor
        }
        Rectangle {
            visible: cover.mode === "download"
            width: parent.width
            height: Theme.paddingSmall / 2
            color: Theme.rgba(Theme.primaryColor, 0.2)

            Rectangle {
                width: parent.width * downloads.downloadingProgress
                height: parent.height
                color: Theme.highlightColor
            }
        }
    }

    // Mute only with a voice to mute.
    CoverActionList {
        enabled: cover.mode === "navigation" && routing.voiceAvailable
        CoverAction {
            iconSource: routing && routing.voiceEnabled ? "image://theme/icon-cover-mute"
                                                        : "image://theme/icon-cover-unmute"
            onTriggered: routing.voiceEnabled = !routing.voiceEnabled
        }
        CoverAction {
            iconSource: "image://theme/icon-cover-cancel"
            onTriggered: routing.close()
        }
    }
    CoverActionList {
        enabled: cover.mode === "navigation" && !routing.voiceAvailable
        CoverAction {
            iconSource: "image://theme/icon-cover-cancel"
            onTriggered: routing.close()
        }
    }
    CoverActionList {
        enabled: cover.mode === "recording"
        CoverAction {
            iconSource: "image://theme/icon-cover-favorite"
            onTriggered: map.saveAndStopTrackRecording()
        }
    }
    CoverActionList {
        enabled: cover.mode === "download"
        CoverAction {
            iconSource: "image://theme/icon-cover-cancel"
            onTriggered: downloads.cancelAll()
        }
    }
    // Opens the app when the route needs confirming first.
    CoverActionList {
        enabled: cover.mode === "route"
        CoverAction {
            iconSource: "image://theme/icon-cover-play"
            onTriggered: {
                if (routing.canStart && routing.startIsMyPosition && routing.disclaimerAccepted)
                    routing.start()
                else
                    cover.activateRequested()
            }
        }
    }
    CoverActionList {
        enabled: cover.mode === "idle"
        CoverAction {
            iconSource: "image://theme/icon-cover-search"
            onTriggered: {
                cover.activateRequested()
                mapPage.openSearchFromCover()
            }
        }
    }
}
