import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
Page {
    id:page
    readonly property bool dark:Theme.colorScheme===Theme.LightOnDark
    Rectangle {anchors.fill:parent;color:Style.surface(page.dark)}
    SilicaFlickable {anchors.fill:parent;contentHeight:content.height
        Column {id:content;width:parent.width;spacing:Theme.paddingMedium
            SailNavHeader {title:appInfo.localized("cmf_ui_66")}
            Label {x:Theme.horizontalPageMargin;width:parent.width-2*x;wrapMode:Text.Wrap;color:Style.ink(page.dark);text:appInfo.localized("cmf_voice_help")}
        }
    }
}
