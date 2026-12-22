import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Page {
    id: page
    allowedOrientations: Orientation.All
    property QtObject mapItem
    property real logSize: 0
    onStatusChanged: if (status === PageStatus.Activating) logSize = appSettings.logSize()
    property var stats: ({})
    property string issue: ""
    function receiverLabel(state) {
        switch (state) {
        case -2: return qsTr("No connection")
        case 0: return qsTr("Receiver error")
        case 1: return qsTr("Unavailable")
        case 2: return qsTr("Acquiring")
        case 3: return qsTr("Available")
        default: return qsTr("Connecting")
        }
    }
    function update() {
        stats = mapItem ? mapItem.receiverStatus() : {}
    }
    Component.onCompleted: update()
    Timer {
        repeat: true
        interval: 1000
        triggeredOnStart: true
        running: !!page.mapItem && page.status === PageStatus.Active && Qt.application.state === Qt.ApplicationActive
        onTriggered: page.update()
    }
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height + Theme.paddingLarge
        Column {
            id: content
            width: parent.width
            PageHeader { title: qsTr("Diagnostics") }
            TextSwitch {
                text: appInfo.localized("enable_logging")
                description: appInfo.localized("enable_logging_warning_message")
                             + (checked ? "\n" + appInfo.localized("log_file_size", [appInfo.formatSize(page.logSize)])
                                        : "")
                automaticCheck: false
                checked: appSettings.logging
                onClicked: {
                    appSettings.logging = !checked
                    page.logSize = appSettings.logSize()
                }
            }
            Column {
                width: parent.width
                visible: !!page.mapItem
                SectionHeader { text: qsTr("GPS receiver") }
                DetailItem {
                    label: qsTr("Status")
                    value: page.stats.state === undefined ? qsTr("Idle") : page.receiverLabel(page.stats.state)
                }
                DetailItem {
                    visible: page.stats.visible >= 0
                    label: qsTr("Satellites used / visible")
                    value: page.stats.used + " / " + page.stats.visible
                }
                DetailItem {
                    label: qsTr("First fresh fix ≤ 100 m")
                    value: page.stats.firstMs >= 0
                           ? (page.stats.firstMs / 1000).toFixed(1) + " s  ·  " + Math.ceil(page.stats.accuracy) + " m"
                           : "—"
                }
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
            SectionHeader { text: qsTr("Online positioning") }
            DetailItem {
                label: "beaconDB"
                value: page.stats.beacon || qsTr("Idle")
            }
            DetailItem {
                label: "HERE"
                value: page.stats.here || qsTr("Idle")
            }
            DetailItem {
                label: qsTr("Requests")
                value: String(page.stats.requests || 0)
            }
            SectionHeader { text: qsTr("Local comparison") }
            PageLabel {
                text: qsTr("Share new coordinates with the local diagnostic for two minutes.")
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
            SectionHeader { text: appInfo.localized("rv_reviews") }
            ValueButton {
                label: appInfo.localized("rv_clear")
                enabled: !mangrove.busy
                onClicked: {
                    mangrove.clearCache()
                    cacheFeedback.text = appInfo.localized(mangrove.message)
                }
            }
            ReviewLabel {
                id: cacheFeedback
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                secondary: true
            }
        }
        VerticalScrollDecorator {}
    }
}
