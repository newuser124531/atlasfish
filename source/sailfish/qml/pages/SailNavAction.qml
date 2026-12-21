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
    height: Math.max(action.compact ? Theme.itemSizeSmall : Theme.itemSizeMedium,
                     (action.compact ? Theme.fontSizeSmall : Theme.fontSizeMedium) * 2.35)
    Accessible.name: text
    Accessible.role: Accessible.Button
    Rectangle {
        anchors.fill: parent
        anchors.margins: 2
        radius: Math.min(height / 2, Theme.paddingLarge)
        opacity: action.enabled ? 1 : 0.45
        color: action.destructive ? Qt.tint(Style.surface(action.dark), Style.alpha(Theme.errorColor, 0.14))
              : action.highlighted ? Style.selected(action.dark) : action.primary ? Style.action(action.dark) : Style.card(action.dark)
        border.color: action.destructive ? Style.alpha(Theme.errorColor, 0.40)
                    : action.primary || action.highlighted ? Style.alpha(Theme.highlightColor, 0.45)
                    : Style.outline(action.dark)
        border.width: 1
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
        font.weight: action.primary ? Font.Medium : Font.Normal
        opacity: action.enabled ? 1 : 0.65
        color: action.destructive ? Style.ambienceInk(Theme.errorColor, Style.surface(action.dark))
               : action.primary ? Style.actionInk(action.dark) : Style.ink(action.dark)
    }
}
