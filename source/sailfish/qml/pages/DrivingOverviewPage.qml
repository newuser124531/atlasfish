import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Page {
    id: page
    property QtObject routing
    signal showOnMap()
    readonly property var nav: routing ? routing.navigation : ({})
    readonly property bool approximate: !!routing && routing.navigating && !!nav.planned
    readonly property int currentStep: nav.reviewStep !== undefined ? nav.reviewStep
                                       : nav.areaStep !== undefined ? nav.areaStep
                                       : routing ? routing.nextDrivingStep : -1
    readonly property bool dark: Theme.colorScheme === Theme.LightOnDark
    allowedOrientations: Orientation.All

    Column {
        id: header
        width: parent.width
        spacing: Theme.paddingSmall

        SailNavHeader { title: appInfo.localized("cmf_driving_overview") }
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            visible: page.approximate
            text: appInfo.localized("cmf_review_turn")
            font.pixelSize: Style.detailSize()
            color: Style.muted(page.dark)
            wrapMode: Text.Wrap
        }
        SailNavAction {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            enabled: page.routing.drivingSteps.length > 0
            primary: false
            compact: true
            text: appInfo.localized("search_show_on_map")
            onClicked: page.showOnMap()
        }
    }

    SilicaListView {
        id: steps
        clip: true
        anchors { top: header.bottom; bottom: parent.bottom; left: parent.left; right: parent.right }
        model: page.routing.drivingSteps
        currentIndex: -1

        delegate: Item {
            readonly property bool nextStep: page.routing.navigating && index === page.currentStep
            Accessible.role: page.approximate ? Accessible.Button : Accessible.StaticText
            Accessible.name: instructionsText.text
            Accessible.onPressAction: if (page.approximate) page.routing.reviewTurn(index)
            MouseArea {
                anchors.fill: parent
                enabled: page.approximate
                onClicked: page.routing.reviewTurn(index)
            }
            width: steps.width
            height: Math.max(Theme.itemSizeMedium, instructions.height + 2 * Theme.paddingSmall)

            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: Math.max(2, Theme.paddingSmall / 4)
                visible: nextStep
                color: Theme.highlightColor
            }
            Icon {
                id: turn
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.iconSizeMedium
                height: width
                sourceSize: Qt.size(width, height)
                source: "../../icons/navigation/" + modelData.icon
                color: Style.ink(page.dark)

                Label {
                    anchors.centerIn: parent
                    visible: modelData.exit > 0
                    text: modelData.exit || ""
                    font.pixelSize: Style.detailSize()
                    font.bold: true
                    color: Style.ink(page.dark)
                }
            }
            Column {
                id: instructions
                anchors {
                    left: turn.right
                    leftMargin: Theme.paddingMedium
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                spacing: Theme.paddingSmall / 2

                Label {
                    width: parent.width
                    id: instructionsText
                    text: page.approximate && modelData.destination ? appInfo.localized("destination")
                          : modelData.instruction || modelData.street
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: Style.ink(page.dark)
                    font.pixelSize: Style.bodySize()
                    font.bold: nextStep
                }
                Label {
                    width: parent.width
                    text: nextStep && page.nav.reviewStep === undefined
                          ? page.nav.areaDistance || page.nav.distanceToDrivingStep || modelData.distance
                          : modelData.distance
                    color: Style.muted(page.dark)
                    font.pixelSize: Style.detailSize()
                }
            }
        }
        VerticalScrollDecorator {}
    }

    onStatusChanged: {
        if (status === PageStatus.Active && currentStep >= 0 && currentStep < steps.count)
            steps.positionViewAtIndex(currentStep, ListView.Beginning)
    }
}
