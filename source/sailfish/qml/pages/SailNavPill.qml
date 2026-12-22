import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

// A single-line selector. The visual inset never reduces the touch target.
BackgroundItem {
    id: pill
    property string text: ""
    property string iconSource: ""
    property bool selected: false
    property bool subtle: false
    readonly property bool dark: Theme.colorScheme === Theme.LightOnDark
    readonly property bool accented: highlighted || selected
    readonly property color foreground: accented ? Style.actionInk(dark) : Style.ink(dark)
    readonly property real inset: subtle ? Theme.paddingSmall : Theme.paddingSmall / 2
    readonly property real sidePadding: subtle ? Theme.paddingMedium : Theme.paddingMedium + Theme.paddingSmall / 2

    implicitWidth: Math.max(Theme.itemSizeSmall, Math.ceil(contents.implicitWidth + 2 * sidePadding))
    implicitHeight: Math.max(Theme.itemSizeSmall, Math.ceil(Style.detailSize() * 1.5) + 2 * Theme.paddingSmall)
    width: implicitWidth
    height: implicitHeight
    Accessible.name: text
    Accessible.role: Accessible.Button

    Rectangle {
        anchors.fill: parent
        anchors.topMargin: pill.inset
        anchors.bottomMargin: pill.inset
        radius: height / 2
        color: pill.accented ? Style.selected(pill.dark)
                             : pill.subtle ? Style.alpha(Style.surface(pill.dark), 0.94) : Style.surface(pill.dark)
        border.width: 1
        border.color: pill.accented ? Style.alpha(pill.foreground, 0.60)
                                   : Style.alpha(Theme.primaryColor, pill.subtle ? 0.10 : 0.16)
    }

    Row {
        id: contents
        anchors.centerIn: parent
        spacing: Theme.paddingSmall
        opacity: pill.enabled ? 1 : 0.48
        Icon {
            anchors.verticalCenter: parent.verticalCenter
            visible: pill.iconSource !== ""
            source: pill.iconSource
            width: Theme.iconSizeSmallPlus
            height: width
            color: pill.foreground
        }
        Label {
            anchors.verticalCenter: parent.verticalCenter
            text: pill.text
            textFormat: Text.PlainText
            font.pixelSize: Style.detailSize()
            wrapMode: Text.NoWrap
            maximumLineCount: 1
            color: pill.foreground
        }
    }
}
