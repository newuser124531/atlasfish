import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Page {
    palette.primaryColor: Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor: Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)

    id: page
    property QtObject mapItem
    property var receiver: ({})

    function refreshReceiver() {
        receiver = mapItem ? mapItem.receiverStatus() : {}
    }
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
    Timer {
        interval: 1000
        repeat: true
        triggeredOnStart: true
        running: !!page.mapItem && page.status === PageStatus.Active && Qt.application.state === Qt.ApplicationActive
        onTriggered: page.refreshReceiver()
    }
    allowedOrientations: Orientation.All
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height
        Column {
            id: content
            width: parent.width
            spacing: Theme.paddingSmall
            SailNavHeader { title: appInfo.localized("cmf_ui_74") }
            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                spacing: Theme.paddingMedium
                Image {
                    width: Theme.itemSizeSmall
                    height: width
                    fillMode: Image.PreserveAspectFit
                    source: "../../icons/branding/atlasfish.png"
                }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: appInfo.version
                    color: Theme.secondaryColor
                    font.pixelSize: Style.detailSize()
                }
            }
            PageLabel { text: appInfo.localized("cmf_independent"); wrapMode: Text.Wrap; color: Theme.secondaryColor; font.pixelSize: Style.detailSize() }
            PageLabel { text: "© OpenStreetMap contributors · ODbL"; wrapMode: Text.Wrap; font.pixelSize: Style.detailSize() }
            Separator { x: Theme.horizontalPageMargin; width: parent.width - 2 * x }
            MenuRow { compact:true; icon:"image://theme/icon-m-document"; text:appInfo.localized("cmf_licences"); onClicked:pageStack.push(Qt.resolvedUrl("HtmlPage.qml"),{title:text,file:"licences.html"}) }
            MenuRow { compact:true; icon:"image://theme/icon-m-location"; text:appInfo.localized("cmf_map_attribution"); onClicked:pageStack.push(Qt.resolvedUrl("HtmlPage.qml"),{title:text,file:"copyright.html"}) }
            MenuRow { compact:true; icon:"image://theme/icon-m-link"; text:"Transitous"; onClicked:Qt.openUrlExternally("https://transitous.org/sources/") }
            Column {
                width: parent.width
                visible: !!page.mapItem
                SectionHeader { text: qsTr("GPS receiver") }
                DetailItem {
                    label: qsTr("Status")
                    value: page.receiver.state === undefined ? qsTr("Idle") : page.receiverLabel(page.receiver.state)
                }
                DetailItem {
                    visible: page.receiver.visible >= 0
                    label: qsTr("Satellites used / visible")
                    value: page.receiver.used + " / " + page.receiver.visible
                }
                DetailItem {
                    label: qsTr("First fresh fix ≤ 100 m")
                    value: page.receiver.firstMs >= 0
                           ? (page.receiver.firstMs / 1000).toFixed(1) + " s  ·  " + Math.ceil(page.receiver.accuracy) + " m"
                           : "—"
                }
            }
            Item { width: 1; height: Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
