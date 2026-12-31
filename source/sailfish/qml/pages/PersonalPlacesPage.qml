import QtQuick 2.6
import Sailfish.Silica 1.0
import app.atlasfish 1.0
import "SailNavStyle.js" as Style

Page {
    id: page
    allowedOrientations: Orientation.All
    property QtObject planner
    property var mapPoint: ({})
    property var home: ({})
    property var work: ({})
    property string message: ""
    signal directions(var place, int mode)
    signal chooseRequested(string key)
    signal addressRequested(string key)
    signal currentRequested(string key)

    readonly property var travelModes: [
        { mode: Routing.Vehicle, title: appInfo.localized("cmf_ui_1"), icon: "car" },
        { mode: Routing.Transit, title: appInfo.localized("cmf_ui_2"), icon: "train" },
        { mode: Routing.Pedestrian, title: appInfo.localized("cmf_ui_3"), icon: "walk" },
        { mode: Routing.Bicycle, title: appInfo.localized("cmf_ui_4"), icon: "bike" }
    ]

    function refresh() {
        home = planner.personalPlace("home")
        work = planner.personalPlace("work")
    }
    function save(key) {
        message = planner.setPersonalPlace(key, mapPoint) ? "Saved privately on this device." : "Could not save this place."
        refresh()
    }
    function clearPlace(key) {
        pageStack.push(Qt.resolvedUrl("MessageDialog.qml"), {
            title: "Clear saved place?",
            message: "Remove this private shortcut from Newuser Atlas?",
            acceptAction: function() { page.planner.clearPersonalPlace(key); page.refresh() }
        })
    }

    Component.onCompleted: refresh()
    onStatusChanged: if (status === PageStatus.Active && planner) refresh()

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height

        Column {
            id: content
            width: parent.width
            spacing: Theme.paddingSmall

            SailNavHeader { title: appInfo.localized("cmf_ui_31") }
            PageLabel {
                visible: page.mapPoint.lat !== undefined
                text: visible ? "Selected place: " + page.mapPoint.name : ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.pixelSize: Style.detailSize()
                color: Theme.secondaryColor
            }

            Repeater {
                model: [
                    { key: "home", icon: "home", title: appInfo.localized("cmf_ui_32"), saved: page.home },
                    { key: "work", icon: "location", title: appInfo.localized("cmf_ui_33"), saved: page.work }
                ]
                Column {
                    id: entry
                    readonly property string placeKey: modelData.key
                    readonly property var place: modelData.saved
                    readonly property bool saved: place.lat !== undefined
                    width: content.width

                    ListItem {
                        id: locationRow
                        width: parent.width
                        contentHeight: Math.max(Theme.itemSizeMedium, details.implicitHeight + 2 * Theme.paddingSmall)
                        onClicked: openMenu()
                        menu: ContextMenu {
                            MenuItem {
                                text: appInfo.localized(entry.saved ? "cmf_ui_30" : "cmf_ui_29")
                                onClicked: page.addressRequested(entry.placeKey)
                            }
                            MenuItem {
                                text: appInfo.localized("cmf_ui_35")
                                onClicked: page.currentRequested(entry.placeKey)
                            }
                            MenuItem {
                                text: appInfo.localized("cmf_ui_36")
                                onClicked: page.chooseRequested(entry.placeKey)
                            }
                            MenuItem {
                                visible: page.mapPoint.lat !== undefined
                                text: appInfo.localized("cmf_ui_37")
                                onClicked: page.save(entry.placeKey)
                            }
                            MenuItem {
                                visible: entry.saved
                                text: "Clear saved place"
                                onClicked: page.clearPlace(entry.placeKey)
                            }
                        }

                        Icon {
                            id: placeIcon
                            anchors.left: parent.left
                            anchors.leftMargin: Theme.horizontalPageMargin
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.iconSizeSmallPlus
                            height: width
                            source: "image://theme/icon-m-" + modelData.icon
                            color: Theme.highlightColor
                        }
                        Column {
                            id: details
                            anchors.left: placeIcon.right
                            anchors.leftMargin: Theme.paddingMedium
                            anchors.right: editButton.left
                            anchors.rightMargin: Theme.paddingSmall
                            anchors.verticalCenter: parent.verticalCenter
                            Label {
                                width: parent.width
                                text: modelData.title
                                font.pixelSize: Style.detailSize()
                                color: Theme.primaryColor
                            }
                            Label {
                                width: parent.width
                                text: entry.saved ? (entry.place.name || modelData.title) : appInfo.localized("cmf_ui_34")
                                textFormat: Text.PlainText
                                wrapMode: Text.Wrap
                                font.pixelSize: Style.detailSize()
                                color: Theme.secondaryColor
                            }
                        }
                        IconButton {
                            id: editButton
                            anchors.right: parent.right
                            anchors.rightMargin: Theme.horizontalPageMargin - Theme.paddingSmall
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.itemSizeSmall
                            height: width
                            icon.source: "image://theme/icon-m-edit"
                            Accessible.name: appInfo.localized(entry.saved ? "cmf_ui_30" : "cmf_ui_29")
                            onClicked: locationRow.openMenu()
                        }
                    }

                    RouteModeStrip {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * x
                        visible: entry.saved && !locationRow.menuOpen
                        modes: page.travelModes
                        onPicked: page.directions(entry.place, mode)
                    }
                    Separator {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * x
                    }
                }
            }

            PageLabel {
                visible: !!page.message
                text: page.message
                wrapMode: Text.Wrap
                color: Theme.highlightColor
            }
        }
        VerticalScrollDecorator {}
    }
}
