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
            MenuRow {
                compact: true
                icon: "image://theme/icon-m-setting"
                text: qsTr("Diagnostics")
                onClicked: pageStack.push(Qt.resolvedUrl("DiagnosticsPage.qml"), { mapItem: page.mapItem })
            }
            Item { width: 1; height: Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
