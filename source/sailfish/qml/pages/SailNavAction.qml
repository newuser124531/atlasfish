import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

BackgroundItem {
    id: action
    property string text: ""
    property bool primary: true
    property bool destructive: false
    property bool compact: false
    property string symbol: ""
    readonly property bool dark: Theme.colorScheme === Theme.LightOnDark
    implicitWidth: Math.min(Theme.itemSizeExtraLarge * 3, caption.implicitWidth + 2 * Theme.paddingLarge)
    height: Math.max(Theme.itemSizeMedium, (action.compact ? Theme.fontSizeSmall : Theme.fontSizeMedium)*2.5)
    Accessible.name: text
    Rectangle {
        anchors.fill: parent
        anchors.margins: 2
        radius: Math.min(height/2,Theme.paddingMedium)
        opacity: action.enabled ? 1 : 0.45
        color: action.destructive ? (action.dark ? "#592F39" : "#FBE8E7")
              : action.highlighted ? Style.selected(action.dark) : action.primary ? Style.action(action.dark) : Style.card(action.dark)
        border.color: action.highlighted && !action.destructive ? Style.accent(action.dark) : Style.outline(action.dark)
        border.width: action.highlighted || action.destructive ? 1 : 0
    }
    Label {
        id: caption
        anchors.centerIn: parent
        width: Math.max(0, parent.width - 2 * Theme.paddingSmall)
        textFormat: Text.PlainText
        text: (action.symbol ? action.symbol + "  " : "") + action.text
        horizontalAlignment: Text.AlignHCenter
        height: Math.max(0,parent.height-2*Theme.paddingSmall)
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.Wrap
        maximumLineCount: 2
        fontSizeMode: Text.FixedSize
        minimumPixelSize: Theme.fontSizeSmall
        elide: Text.ElideRight
        font.pixelSize: action.compact ? Theme.fontSizeSmall : Theme.fontSizeMedium
        font.weight: action.primary ? Font.DemiBold : Font.Normal
        opacity: action.enabled ? 1 : 0.65
        color: action.destructive ? (action.dark ? "#FFDADB" : "#8D2730")
               : action.primary && !action.highlighted ? Style.actionInk(action.dark) : Style.ink(action.dark)
    }
}
