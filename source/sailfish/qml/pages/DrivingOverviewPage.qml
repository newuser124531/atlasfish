import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Page {
    id: page
    property QtObject routing
    signal showOnMap()
    readonly property bool dark: Theme.colorScheme === Theme.LightOnDark
    allowedOrientations: Orientation.All

    Rectangle {
        anchors.fill: parent
        color: Style.surface(page.dark)
    }

    Column {
        id: header
        width: parent.width
        spacing: Theme.paddingSmall

        SailNavHeader { title: appInfo.localized("cmf_driving_overview") }
        SailNavAction {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            enabled: page.routing.drivingSteps.length > 0
            primary: false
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
            readonly property bool nextStep: page.routing.navigating && index === page.routing.nextDrivingStep
            width: steps.width
            height: Math.max(Theme.itemSizeLarge, instructions.height + 2 * Theme.paddingMedium)

            Rectangle {
                anchors.fill: parent
                visible: nextStep
                color: Style.selected(page.dark)
            }
            Icon {
                id: turn
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.iconSizeLarge
                height: width
                sourceSize: Qt.size(width, height)
                source: "../../icons/navigation/" + modelData.icon
                color: Style.ink(page.dark)

                Label {
                    anchors.centerIn: parent
                    visible: modelData.exit > 0
                    text: modelData.exit || ""
                    font.pixelSize: Theme.fontSizeExtraSmall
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
                spacing: Theme.paddingSmall

                Label {
                    width: parent.width
                    text: modelData.instruction || modelData.street
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: Style.ink(page.dark)
                    font.pixelSize: Theme.fontSizeMedium
                    font.bold: nextStep
                }
                Label {
                    width: parent.width
                    text: nextStep && page.routing.navigation.distanceToDrivingStep
                          ? page.routing.navigation.distanceToDrivingStep : modelData.distance
                    color: Style.muted(page.dark)
                    font.pixelSize: Theme.fontSizeSmall
                }
            }
        }
        VerticalScrollDecorator {}
    }

    onStatusChanged: {
        if (status === PageStatus.Active && routing.nextDrivingStep >= 0 && routing.nextDrivingStep < steps.count)
            steps.positionViewAtIndex(routing.nextDrivingStep, ListView.Beginning)
    }
}
