import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Page {
    id: page
    allowedOrientations: Orientation.All
    property QtObject mapItem
    property QtObject planner
    property var stats: ({})
    property string issue: ""
    readonly property var services: [qsTr("Sailfish only"), "beaconDB", "HERE"]
    function update() {
        stats = mapItem ? mapItem.receiverStatus() : {}
    }
    Component.onCompleted: update()
    Timer {
        repeat: true
        interval: 1000
        triggeredOnStart: true
        running: page.status === PageStatus.Active && Qt.application.state === Qt.ApplicationActive
        onTriggered: page.update()
    }
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height + Theme.paddingLarge
        Column {
            id: content
            width: parent.width
            PageHeader { title: qsTr("Positioning") }
            PageLabel {
                text: qsTr("Sailfish satellite and network positioning stay active while AtlasFish needs your location.")
                wrapMode: Text.Wrap
                font.pixelSize: Style.detailSize()
            }
            SectionHeader { text: qsTr("Extra indoor positioning") }
            PageLabel {
                text: qsTr("Choosing a service sends nearby Wi-Fi access point addresses and the serving LTE cell ID to that service. It can infer your position. Lookups can run five times a minute, including during background guidance, and use mobile data when needed. HERE requires a compatible API key and may charge per request.")
                wrapMode: Text.Wrap
                font.pixelSize: Style.detailSize()
                color: Theme.secondaryColor
            }
            ComboBox {
                width: parent.width
                label: qsTr("Service")
                currentIndex: page.stats.provider || 0
                menu: ContextMenu {
                    onActivated: {
                        page.mapItem.setPositioningProvider(index)
                        page.update()
                    }
                    MenuItem { text: page.services[0] }
                    MenuItem { text: page.services[1] }
                    MenuItem { text: page.services[2] }
                }
            }
            ValueButton {
                visible: page.stats.provider === 2
                label: qsTr("HERE credentials")
                value: page.planner && page.planner.hasHereKey && page.planner.hereAllowed ? qsTr("Enabled") : qsTr("Configure")
                onClicked: pageStack.push(Qt.resolvedUrl("ProviderSettingsPage.qml"), {planner: page.planner, advanced: true})
            }
            SailNavAction {
                visible: page.stats.provider === 2 && !!page.planner && !page.planner.hasHereKey
                enabled: !!page.planner && !page.planner.credentialBusy
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Unlock saved key")
                onClicked: page.planner.loadHereKey(true)
            }
            PageLabel {
                visible: page.stats.provider > 0
                text: (page.stats.lookup || qsTr("Idle")) + "  ·  " + (page.stats.requests || 0) + " " + qsTr("requests")
                wrapMode: Text.Wrap
                font.pixelSize: Style.detailSize()
                color: Theme.highlightColor
            }
            SectionHeader { text: qsTr("Location quality") }
            DetailItem {
                label: qsTr("Last accepted")
                value: page.stats.radius > 0 ? page.stats.source + " · " + Math.ceil(page.stats.radius) + " m" : "—"
            }
            DetailItem {
                label: qsTr("Age")
                value: page.stats.age >= 0 ? Math.floor(page.stats.age) + " s" : "—"
            }
            DetailItem {
                label: qsTr("First fresh fix ≤ 100 m")
                value: page.stats.first >= 0 ? (page.stats.first / 1000).toFixed(1) + " s · " + page.stats.firstSource : "—"
            }
            DetailItem {
                label: qsTr("Fresh fixes ≤ 100 m")
                value: String(page.stats.count || 0)
            }
            DetailItem {
                label: qsTr("Longest gap")
                value: page.stats.count > 0 ? (page.stats.gap / 1000).toFixed(1) + " s" : "—"
            }
            PageLabel {
                text: qsTr("These are provider estimates. Repeated timestamps do not count as new fixes. A gap of 20 seconds interrupts live guidance.")
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
                font.pixelSize: Style.detailSize()
            }
            SectionHeader { text: qsTr("Local comparison") }
            PageLabel {
                text: qsTr("For two minutes, allow a local diagnostic running as your phone user to read new AtlasFish coordinates. This is optional. No history is shared.")
                wrapMode: Text.Wrap
                font.pixelSize: Style.detailSize()
                color: Theme.secondaryColor
            }
            SailNavAction {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2 * Theme.horizontalPageMargin
                enabled: !!page.stats.active || !!page.stats.comparison
                text: page.stats.comparison ? qsTr("Stop comparison") : qsTr("Start comparison")
                onClicked: {
                    page.issue = page.mapItem.comparePositions(!page.stats.comparison) ? "" : qsTr("Could not start the local comparison.")
                    page.update()
                }
            }
            PageLabel {
                visible: !page.stats.active || page.issue !== ""
                text: page.issue || qsTr("Tap My position on the map first.")
                wrapMode: Text.Wrap
            }
        }
        VerticalScrollDecorator {}
    }
}
