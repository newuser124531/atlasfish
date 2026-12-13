import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Page {
    palette.primaryColor: Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor: Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)

    Rectangle { anchors.fill: parent; z: -1; color: Style.surface(Theme.colorScheme === Theme.LightOnDark) }
    id: page
    allowedOrientations: Orientation.All
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height
        Column {
            id: content
            width: parent.width
            spacing: Theme.paddingMedium
            SailNavHeader { title: appInfo.localized("cmf_ui_74") }
            Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: Math.min(parent.width-2*Theme.horizontalPageMargin, Theme.itemSizeExtraLarge*4); height: width/4 + 2*Theme.paddingMedium; radius: Theme.paddingMedium; color: "#FFFFFF"
                Image { anchors.fill: parent; anchors.margins: Theme.paddingMedium; fillMode: Image.PreserveAspectFit; source: "../../icons/branding/atlasfish-wordmark.png" }
            }
            Label { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: appInfo.version; color: Style.muted(Theme.colorScheme===Theme.LightOnDark); font.pixelSize: Theme.fontSizeSmall }
            Label { x:Theme.horizontalPageMargin;width:parent.width-2*x;text:appInfo.localized("cmf_independent");wrapMode:Text.Wrap;color:Style.muted(Theme.colorScheme===Theme.LightOnDark);font.pixelSize:Theme.fontSizeMedium }
            Label {x:Theme.horizontalPageMargin;width:parent.width-2*x;text:"© OpenStreetMap contributors · ODbL";wrapMode:Text.Wrap; font.pixelSize:Theme.fontSizeMedium }
            SailNavAction {anchors.horizontalCenter:parent.horizontalCenter;width:parent.width-2*Theme.horizontalPageMargin;primary:false;text:appInfo.localized("cmf_licences");onClicked:pageStack.push(Qt.resolvedUrl("HtmlPage.qml"),{title:appInfo.localized("cmf_licences"),file:"licences.html"})}
            SailNavAction {anchors.horizontalCenter:parent.horizontalCenter;width:parent.width-2*Theme.horizontalPageMargin;primary:false;text:appInfo.localized("cmf_map_attribution");onClicked:pageStack.push(Qt.resolvedUrl("HtmlPage.qml"),{title:appInfo.localized("cmf_map_attribution"),file:"copyright.html"})}
            SailNavAction {anchors.horizontalCenter:parent.horizontalCenter;width:parent.width-2*Theme.horizontalPageMargin;primary:false;text:"Transitous";onClicked:Qt.openUrlExternally("https://transitous.org/sources/")}
            Item { width: 1; height: Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
