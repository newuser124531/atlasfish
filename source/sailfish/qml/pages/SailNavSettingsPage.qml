import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
Page {
    palette.primaryColor: Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor: Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)

    id:page
    allowedOrientations:Orientation.All
    property QtObject planner
    property QtObject routing
    property QtObject mapPage
    readonly property bool dark:Theme.colorScheme===Theme.LightOnDark
    function open(name,args){pageStack.push(Qt.resolvedUrl(name+".qml"),args||{})}
    Rectangle { anchors.fill:parent; color:Style.surface(page.dark) }
    SilicaFlickable { anchors.fill:parent; contentHeight:content.height
        Column { id:content; width:parent.width; spacing:Theme.paddingSmall
            SailNavHeader { title:appInfo.localized("cmf_ui_64") }
            SailNavSectionHeader { text:appInfo.localized("cmf_ui_65") }
            SailNavSettingItem { title:appInfo.localized("cmf_ui_6"); onClicked:page.open("TransitPreferencesPage",{planner:page.planner,persistentDefaults:true}) }
            SailNavSettingItem { title:appInfo.localized("cmf_ui_66"); detail:page.routing.voiceAvailable?page.routing.wantedVoiceLanguageName+" · "+page.routing.selectedVoiceName:appInfo.localized("cmf_voice_available"); onClicked:page.open("SailNavVoicePage",{routing:page.routing}) }
            SailNavSettingItem { title:appInfo.localized("cmf_ui_75"); onClicked:page.open("InterfaceLanguagePage") }
            SailNavSettingItem { title:appInfo.localized("cmf_ui_67"); onClicked:page.open("SettingsPage",{routing:page.routing}) }
            SailNavSectionHeader { text:appInfo.localized("cmf_ui_68") }
            SailNavSettingItem { title:appInfo.localized("cmf_ui_62"); detail:page.planner.preferredProvider; onClicked:page.open("ProviderSettingsPage",{planner:page.planner}) }
            SailNavSectionHeader { text:appInfo.localized("cmf_ui_69") }
            SailNavSettingItem { title:appInfo.localized("cmf_ui_60"); onClicked:page.open("MapsPage") }
            SailNavSettingItem { title:appInfo.localized("cmf_ui_61"); onClicked:page.mapPage.openOfflinePacks() }
            SailNavSettingItem { title:appInfo.localized("cmf_ui_31"); onClicked:page.mapPage.openPersonalPlaces() }
            SailNavSettingItem { title:appInfo.localized("cmf_ui_70"); onClicked:page.open("BookmarksPage") }
            SailNavSettingItem { title:appInfo.localized("cmf_ui_71"); enabled:page.planner.hasSavedJourney; onClicked:{pageStack.pop(page.mapPage,PageStackAction.Immediate);page.mapPage.openSavedJourney()} }
            SailNavSectionHeader { text:appInfo.localized("cmf_ui_72") }
            SailNavSettingItem { title:appInfo.localized("cmf_ui_73"); onClicked:page.open("SailNavAccountSetupPage") }
            SailNavSettingItem { title:appInfo.localized("cmf_ui_74"); onClicked:page.open("SailNavAboutPage") }
            Item { width:1; height:Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
