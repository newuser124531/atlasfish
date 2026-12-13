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
    property QtObject planner
    property QtObject routing
    property QtObject mapPage
    property var mapPoint: ({})
    property string message: ""
    signal personalClicked()
    signal departuresClicked()
    signal savedClicked()
    signal addPlaceClicked()
    SilicaFlickable {
        anchors.fill: parent; contentHeight: content.height
        Column {
            id: content; width: parent.width; spacing: Theme.paddingMedium
            SailNavHeader { title: appInfo.localized("cmf_ui_64") }
            SailNavSectionHeader { text: appInfo.localized("cmf_ui_61") }
            SailNavAction {primary:false; width:parent.width-2*Theme.horizontalPageMargin; anchors.horizontalCenter: parent.horizontalCenter; text: appInfo.localized("cmf_ui_71"); enabled: planner.hasSavedJourney; onClicked: page.savedClicked() }
            SailNavAction {primary:false; width:parent.width-2*Theme.horizontalPageMargin; anchors.horizontalCenter: parent.horizontalCenter; text: "Delete saved journey"; enabled: planner.hasSavedJourney; onClicked: { page.message = planner.deleteJourney() ? "Saved journey deleted." : "Could not delete journey." } }
            Label { x: Theme.horizontalPageMargin; width: parent.width-2*x; visible: !!page.message; text: page.message; color: Style.accent(Theme.colorScheme===Theme.LightOnDark); wrapMode: Text.Wrap }
            SailNavAction {primary:false; width:parent.width-2*Theme.horizontalPageMargin; anchors.horizontalCenter: parent.horizontalCenter; text: appInfo.localized("cmf_ui_90"); onClicked: pageStack.push(Qt.resolvedUrl("MapsPage.qml")) }
            SailNavAction {primary:false; width:parent.width-2*Theme.horizontalPageMargin; anchors.horizontalCenter: parent.horizontalCenter; text: appInfo.localized("cmf_ui_70"); onClicked: pageStack.push(Qt.resolvedUrl("BookmarksPage.qml")) }
            SailNavAction {primary:false; width:parent.width-2*Theme.horizontalPageMargin; anchors.horizontalCenter: parent.horizontalCenter; text: appInfo.localized("cmf_ui_31"); onClicked: page.personalClicked() }
            SailNavSectionHeader { text: appInfo.localized("cmf_ui_65") }
            SailNavAction {primary:false; width:parent.width-2*Theme.horizontalPageMargin; anchors.horizontalCenter: parent.horizontalCenter; text: appInfo.localized("cmf_ui_66"); onClicked: pageStack.push(Qt.resolvedUrl("SailNavVoicePage.qml"), { routing: page.routing }) }
            SailNavSectionHeader { text: appInfo.localized("category_transport") }
            SailNavAction {primary:false; width:parent.width-2*Theme.horizontalPageMargin; anchors.horizontalCenter:parent.horizontalCenter; text:appInfo.localized("cmf_ui_62"); onClicked:pageStack.push(Qt.resolvedUrl("ProviderSettingsPage.qml"),{planner:page.planner}) }
            SailNavAction {primary:false; width:parent.width-2*Theme.horizontalPageMargin; anchors.horizontalCenter: parent.horizontalCenter; text: appInfo.localized("cmf_ui_57"); onClicked: page.departuresClicked() }
            SailNavAction {primary:false; width:parent.width-2*Theme.horizontalPageMargin; anchors.horizontalCenter: parent.horizontalCenter; text: appInfo.localized("cmf_ui_6"); onClicked: pageStack.push(Qt.resolvedUrl("TransitPreferencesPage.qml"), { planner: page.planner, persistentDefaults:true }) }
            SailNavSectionHeader { text: "Contribute to OpenStreetMap" }
            SailNavAction {primary:false; width:parent.width-2*Theme.horizontalPageMargin; anchors.horizontalCenter: parent.horizontalCenter; text: appInfo.localized("cmf_ui_73"); onClicked: pageStack.push(Qt.resolvedUrl("SailNavAccountSetupPage.qml")) }
            SailNavAction {primary:false; width:parent.width-2*Theme.horizontalPageMargin; anchors.horizontalCenter: parent.horizontalCenter; text: appInfo.localized("placepage_add_place_button"); onClicked: page.addPlaceClicked() }
            SailNavSectionHeader { text: appInfo.localized("cmf_ui_74") }
            SailNavAction {primary:false; width:parent.width-2*Theme.horizontalPageMargin; anchors.horizontalCenter: parent.horizontalCenter; text: appInfo.localized("cmf_ui_74"); onClicked: pageStack.push(Qt.resolvedUrl("SailNavAboutPage.qml")) }
            Item { width: 1; height: Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
