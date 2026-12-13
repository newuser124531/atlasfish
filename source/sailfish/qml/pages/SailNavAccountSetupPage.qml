import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Page {
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    Rectangle { anchors.fill: parent; z: -1; color: Style.surface(Theme.colorScheme === Theme.LightOnDark) }
    id: page
    allowedOrientations: Orientation.All
    property string message: ""
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height
        Column {
            id: content
            width: parent.width
            spacing: Theme.paddingMedium
            SailNavHeader { title: "OpenStreetMap" }
            Image { anchors.horizontalCenter: parent.horizontalCenter; width: Theme.itemSizeLarge; height: width; fillMode: Image.PreserveAspectFit; source: "../../icons/branding/atlasfish.png" }
            Label { x: Theme.horizontalPageMargin; width: parent.width-2*x; text: osmAccount.loggedIn ? "Signed in as " + (osmAccount.userName || "OpenStreetMap contributor") : "Connect your own OpenStreetMap account"; textFormat: Text.PlainText; font.bold: true; color: Style.accent(Theme.colorScheme === Theme.LightOnDark); wrapMode: Text.Wrap }
            Label { x: Theme.horizontalPageMargin; width: parent.width-2*x; text: "Sign in securely using OpenStreetMap. Your password is entered on the OpenStreetMap website, not in AtlasFish."; wrapMode: Text.Wrap; font.pixelSize: Theme.fontSizeSmall }
            Label { x: Theme.horizontalPageMargin; width: parent.width-2*x; visible: page.message !== ""; text: page.message; wrapMode: Text.Wrap; font.pixelSize: Theme.fontSizeSmall }
            SailNavAction { anchors.horizontalCenter: parent.horizontalCenter; width: parent.width-2*Theme.horizontalPageMargin; primary: false; text: osmAccount.loggedIn ? "Manage OSM account" : "Sign in to OpenStreetMap"; enabled: osmAccount.loggedIn || osmAccount.sailNavClientId !== ""; onClicked: pageStack.push(Qt.resolvedUrl("OsmAccountPage.qml")) }
            Label { x: Theme.horizontalPageMargin; width: parent.width-2*x; text: "Edits are public; saved places remain separate."; wrapMode: Text.Wrap; font.pixelSize: Theme.fontSizeExtraSmall; color: Style.muted(Theme.colorScheme===Theme.LightOnDark) }
            Item { width: 1; height: Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
