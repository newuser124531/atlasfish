import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page
    allowedOrientations: Orientation.All
    property QtObject planner
    property QtObject routing
    property QtObject mapPage

    function open(name, properties) {
        pageStack.push(Qt.resolvedUrl(name + ".qml"), properties || {})
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height + Theme.paddingLarge

        Column {
            id: content
            width: parent.width

            PageHeader { title: appInfo.localized("settings") }
            ValueButton {
                label: appInfo.localized("cmf_storage_title")
                value: mapsStorage.currentName
                onClicked: page.open("StoragePage")
            }
            ValueButton {
                label: appInfo.localized("cmf_ui_67")
                onClicked: page.open("SettingsPage", {routing: page.routing, mapItem: page.mapPage.mapItem})
            }
            ValueButton {
                label: appInfo.localized("cmf_ui_75")
                onClicked: page.open("InterfaceLanguagePage")
            }

            SectionHeader { text: appInfo.localized("cmf_ui_65") }
            ValueButton {
                label: appInfo.localized("cmf_ui_6")
                onClicked: page.open("TransitPreferencesPage", {planner: page.planner, persistentDefaults: true})
            }
            ValueButton {
                label: appInfo.localized("cmf_ui_66")
                value: !page.routing.voiceAvailable ? appInfo.localized("cmf_voice_available")
                     : page.routing.wantedVoiceLanguageName + " · " + page.routing.selectedVoiceName
                onClicked: page.open("SailNavVoicePage", {routing: page.routing})
            }
            ValueButton {
                label: appInfo.localized("cmf_ui_62")
                value: page.planner.preferredProvider
                onClicked: page.open("ProviderSettingsPage", {planner: page.planner})
            }

            SectionHeader { text: appInfo.localized("cmf_ui_69") }
            ValueButton {
                label: appInfo.localized("cmf_ui_60")
                onClicked: page.open("MapsPage")
            }
            ValueButton {
                label: appInfo.localized("cmf_ui_31")
                onClicked: page.mapPage.openPersonalPlaces()
            }
            ValueButton {
                label: appInfo.localized("cmf_ui_70")
                onClicked: page.open("BookmarksPage")
            }
            ValueButton {
                label: appInfo.localized("cmf_ui_71")
                enabled: page.planner.hasSavedJourney
                onClicked: {
                    pageStack.pop(page.mapPage, PageStackAction.Immediate)
                    page.mapPage.openSavedJourney()
                }
            }

            SectionHeader { text: appInfo.localized("cmf_ui_72") }
            ReviewMode {}
            ValueButton {
                label: appInfo.localized("rv_mine")
                onClicked: page.open("MyReviewsPage", { mapPage: page.mapPage })
            }
            ValueButton {
                label: appInfo.localized("rv_clear")
                enabled: !mangrove.busy
                onClicked: mangrove.clearCache()
            }
            ReviewLabel {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: mangrove.message === "rv_cleared" ? appInfo.localized(mangrove.message) : ""
                secondary: true
            }
            ValueButton {
                label: appInfo.localized("cmf_ui_73")
                onClicked: page.open("SailNavAccountSetupPage")
            }
            ValueButton {
                label: appInfo.localized("cmf_ui_74")
                onClicked: page.open("SailNavAboutPage", { mapItem: page.mapPage.mapItem })
            }
        }
        VerticalScrollDecorator {}
    }
}
