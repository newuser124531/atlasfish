// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as SailNavStyle

Item {
    id: panel
    property var navigation: ({})
    property string locationStatus
    property var plannedSteps: []
    property QtObject routing
    readonly property int guidedIndex: navigation.areaStep !== undefined ? navigation.areaStep
                                      : Math.max(0, routing ? routing.nextDrivingStep : 0)
    readonly property bool reviewing: navigation.reviewStep !== undefined
    readonly property int plannedIndex: reviewing ? navigation.reviewStep : guidedIndex
    property bool landscape
    readonly property real margin: Theme.paddingSmall
    readonly property real turnIconSize: landscape ? Theme.iconSizeLarge : Theme.iconSizeLarge + Theme.paddingSmall
    readonly property real streetBottom: streetBar.visible ? streetBar.height : 0
    readonly property color surfaceColor: SailNavStyle.ambienceSurface(Theme.colorScheme === Theme.LightOnDark, Theme.highlightColor)
    readonly property color turnColor: surfaceColor
    readonly property color cardTextColor: SailNavStyle.ambienceInk(Theme.highlightColor, turnColor)
    readonly property color streetTextColor: SailNavStyle.contrastInk(surfaceColor)

    height: locationBanner.visible ? locationBanner.height
                                   : Math.max(turnColumn.height, speedLimit.visible ? speedLimit.y + speedLimit.height : 0,
                                              rightHeight)
    // The street and lanes bars, all that reaches the right edge; the controls there only need to clear these.
    readonly property real rightHeight: locationBanner.visible ? locationBanner.height
                                        : lanesBar.visible ? lanesBar.y + lanesBar.height : streetBottom
    readonly property var streetParts: navigation.streetParts && navigation.streetParts.length
        ? navigation.streetParts : navigation.street ? [{text: navigation.street}] : []

    Rectangle {
        id: locationBanner
        visible: panel.locationStatus !== ""
        width: parent.width
        height: plannedColumn.height + 2 * Theme.paddingMedium
        radius: Theme.paddingMedium
        color: panel.surfaceColor

        // Review the planned sequence without implying that a turn is due now.
        Column {
            id: plannedColumn
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.paddingMedium
            spacing: Theme.paddingSmall
            Item {
                width: parent.width
                height: Math.max(statusText.implicitHeight, controls.visible ? controls.height : 0)
                Label {
                    id: statusText
                    width: parent.width - (controls.visible ? controls.width + Theme.paddingSmall : 0)
                    anchors.verticalCenter: parent.verticalCenter
                    text: (panel.reviewing || !navigation.areaDistance
                           ? appInfo.localized("cmf_driving_overview") : navigation.areaDistance)
                          + " · " + panel.locationStatus
                    font.pixelSize: SailNavStyle.detailSize()
                    color: panel.cardTextColor
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
                Row {
                    id: controls
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !!navigation.planned && panel.plannedSteps.length > 0
                    MapButton {
                        flat: true
                        source: "image://theme/icon-m-back"
                        description: appInfo.localized("back")
                        enabled: panel.plannedIndex > 0
                        onClicked: panel.routing.reviewTurn(panel.plannedIndex - 1)
                    }
                    MapButton {
                        flat: true
                        source: "image://theme/icon-m-speaker-on"
                        description: appInfo.localized("cmf_repeat_turn")
                        enabled: panel.routing && panel.routing.voiceEnabled
                        onClicked: panel.routing.repeatGuidance()
                    }
                    MapButton {
                        flat: true
                        source: "image://theme/icon-m-forward"
                        description: appInfo.localized("next_button")
                        enabled: panel.plannedIndex + 1 < panel.plannedSteps.length
                        onClicked: panel.routing.reviewTurn(panel.plannedIndex + 1)
                    }
                }
            }
            Repeater {
                model: locationBanner.visible ? (panel.landscape ? 1 : 2) : 0
                delegate: Row {
                    readonly property int stepIndex: Math.max(0, panel.plannedIndex) + index
                    readonly property var step: panel.plannedSteps[stepIndex] || ({})
                    readonly property string instruction: step.destination ? appInfo.localized("destination")
                        : step.instruction || step.street ||
                        (index === 0 ? (navigation.street || "") : "")
                    readonly property string arrow: step.icon ||
                        (index === 0 ? (navigation.turnIcon || "") : "")
                    visible: !!instruction || !!arrow
                    width: plannedColumn.width
                    spacing: Theme.paddingMedium
                    Icon {
                        visible: !!parent.arrow
                        width: Theme.iconSizeSmallPlus
                        height: width
                        sourceSize: Qt.size(width, height)
                        anchors.verticalCenter: parent.verticalCenter
                        source: parent.arrow ? "../../icons/navigation/" + parent.arrow : ""
                        color: panel.streetTextColor
                        Label {
                            anchors.centerIn: parent
                            visible: parent.parent.step.exit > 0
                            text: parent.parent.step.exit || ""
                            color: panel.cardTextColor
                            font.pixelSize: Theme.fontSizeExtraSmall
                        }
                    }
                    Label {
                        width: Math.max(0, parent.width - Theme.iconSizeSmallPlus - parent.spacing)
                        anchors.verticalCenter: parent.verticalCenter
                        text: (parent.stepIndex < panel.plannedSteps.length
                               ? (parent.stepIndex + 1) + "/" + panel.plannedSteps.length + "  " : "")
                              + parent.instruction
                        textFormat: Text.PlainText
                        font.pixelSize: index === 0 ? SailNavStyle.bodySize() : SailNavStyle.detailSize()
                        color: panel.streetTextColor
                        wrapMode: Text.Wrap
                        maximumLineCount: panel.landscape || index > 0 ? 1 : 2
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }

    Column {
        id: turnColumn
        visible: !locationBanner.visible
        spacing: margin

        Rectangle {
            id: turnCard
            visible: !!navigation.turnIcon || !!navigation.distanceToTurn
            width: Math.max(panel.turnIconSize, turnContent.implicitWidth) + 2 * Theme.paddingSmall
            height: turnContent.height + 2 * Theme.paddingSmall
            radius: Theme.paddingMedium
            color: panel.turnColor

            Column {
                id: turnContent
                anchors.centerIn: parent
                spacing: Theme.paddingSmall / 2

                Icon {
                    visible: !!navigation.turnIcon
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: panel.turnIconSize
                    height: width
                    sourceSize: Qt.size(width, height)
                    source: navigation.turnIcon ? "../../icons/navigation/" + navigation.turnIcon : ""
                    color: cardTextColor

                    // The exit to take from a roundabout, in the middle of its arrow.
                    Label {
                        anchors.centerIn: parent
                        visible: navigation.roundaboutExit > 0
                        text: navigation.roundaboutExit || ""
                        color: cardTextColor
                        font.pixelSize: SailNavStyle.bodySize()
                        font.bold: true
                    }
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: !!navigation.distanceToTurn
                    text: navigation.distanceToTurn || ""
                    color: cardTextColor
                    font.pixelSize: SailNavStyle.titleSize()
                    font.weight: Font.Medium
                }
            }
        }
        Rectangle {
            visible: !!navigation.nextTurnIcon
            width: turnCard.width
            height: Theme.iconSizeSmallPlus + Theme.paddingSmall
            radius: Theme.paddingSmall
            color: panel.turnColor

            Icon {
                anchors.centerIn: parent
                width: Theme.iconSizeSmallPlus
                height: width
                sourceSize: Qt.size(width, height)
                source: navigation.nextTurnIcon ? "../../icons/navigation/" + navigation.nextTurnIcon : ""
                color: cardTextColor
            }
        }
    }

    // Below the turn cards in portrait, right of them in landscape.
    RoadSign {
        id: speedLimit
        visible: !locationBanner.visible && !!navigation.speedLimit
        x: landscape && turnColumn.height > 0 ? turnColumn.width + margin : 0
        y: !landscape && turnColumn.height > 0 ? turnColumn.height + margin
             : streetBottom > 0 ? streetBottom + margin : 0
        width: panel.turnIconSize + 2 * Theme.paddingSmall
        text: navigation.speedLimit || ""
        alert: !!navigation.speedLimitExceeded
    }

    Rectangle {
        id: streetBar
        visible: !locationBanner.visible && streetParts.length > 0
        anchors {
            left: turnColumn.right
            leftMargin: turnColumn.height > 0 ? Theme.paddingMedium : 0
            right: parent.right
        }
        height: streetRow.height + 2 * Theme.paddingSmall
        radius: Theme.paddingMedium
        color: panel.surfaceColor
        clip: true

        Row {
            id: streetRow
            anchors.centerIn: parent
            width: Math.min(implicitWidth, parent.width - 2 * Theme.paddingMedium)
            spacing: Theme.paddingSmall

            Repeater {
                model: panel.streetParts

                // Road numbers as filled shields; exit numbers outlined, unlike any road shield.
                Item {
                    readonly property bool exit: !!modelData.exit
                    readonly property bool shield: !!modelData.shield || exit

                    width: shield ? shieldRect.width
                                  : Math.min(partLabel.implicitWidth,
                                             Math.max(0, streetBar.width - 2 * Theme.paddingMedium - x))
                    height: partLabel.height

                    Rectangle {
                        id: shieldRect
                        visible: parent.shield
                        anchors.verticalCenter: parent.verticalCenter
                        width: partLabel.implicitWidth + 2 * Theme.paddingSmall
                        height: partLabel.height
                        radius: Theme.paddingSmall / 2
                        color: modelData.color || "transparent"
                        border.width: parent.exit ? Theme.dp(2) : Theme.dp(1)
                        border.color: parent.exit ? streetTextColor : modelData.textColor || "transparent"
                    }
                    Label {
                        id: partLabel
                        x: parent.shield ? Theme.paddingSmall : 0
                        width: parent.shield ? implicitWidth : parent.width
                        text: modelData.text
                        textFormat: Text.PlainText
                        font.pixelSize: SailNavStyle.bodySize()
                        font.bold: parent.shield
                        color: parent.shield && !parent.exit && modelData.textColor ? modelData.textColor : streetTextColor
                        truncationMode: TruncationMode.Fade
                    }
                }
            }
        }
    }

    Rectangle {
        id: lanesBar

        readonly property var lanes: navigation.lanes || []

        // Centered under the street bar; in landscape only pushed right when they would reach the speed limit.
        readonly property real minX: landscape && speedLimit.visible ? speedLimit.x + speedLimit.width + margin : 0

        visible: !locationBanner.visible && lanes.length > 0
        x: Math.max(minX, streetBar.x + (streetBar.width - width) / 2)
        y: streetBar.visible ? streetBottom + margin : 0
        width: lanesRow.width + 2 * Theme.paddingMedium
        height: visible ? Theme.iconSizeMedium + 2 * Theme.paddingSmall : 0
        radius: Theme.paddingMedium
        color: panel.turnColor

        Row {
            id: lanesRow
            anchors.centerIn: parent

            Repeater {
                model: lanesBar.lanes

                Icon {
                    width: Theme.iconSizeMedium
                    height: width
                    sourceSize: Qt.size(width, height)
                    source: "../../icons/navigation/" + modelData.icon
                    color: cardTextColor
                    opacity: modelData.active ? 1.0 : 0.38
                }
            }
        }
    }
}
