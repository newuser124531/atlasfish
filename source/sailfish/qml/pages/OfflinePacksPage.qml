import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
Page {
    palette.primaryColor: Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor: Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)

    id:page
    property QtObject planner
    property var stop: ({})
    readonly property bool dark:Theme.colorScheme===Theme.LightOnDark
    Rectangle {anchors.fill:parent;z:-1;color:Style.surface(page.dark)}
    SilicaFlickable {anchors.fill:parent;contentHeight:content.height;clip:true
        Column {id:content;width:parent.width;spacing:Theme.paddingMedium
            SailNavHeader {title:appInfo.localized("cmf_ui_61")}

            SailNavSectionHeader {text:appInfo.localized("maps_storage_downloaded")}
            SailNavSettingItem {title:appInfo.localized("cmf_ui_90");detail:"Walking, cycling, driving and native transport coverage";onClicked:pageStack.push(Qt.resolvedUrl("MapsPage.qml"))}

            Item {width:1;height:Theme.paddingLarge}
        }
        VerticalScrollDecorator{}
    }
}
