import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

BackgroundItem {
    id: action
    property string text: ""
    property bool primary: true
    property bool destructive: false
    property bool compact: false
    property bool overMap: false
    property string symbol: ""
    readonly property bool dark: Theme.colorScheme === Theme.LightOnDark
    readonly property real labelPadding: compact ? Theme.paddingSmall : Theme.paddingMedium
    implicitWidth: Math.min(Theme.itemSizeExtraLarge * 3, caption.implicitWidth + 2 * labelPadding)
    implicitHeight: Math.max(Theme.itemSizeSmall, caption.implicitHeight + 2 * Theme.paddingSmall)
    height: implicitHeight
    Accessible.name: text
    Accessible.role: Accessible.Button
    Rectangle {
        anchors.fill: parent
        anchors.margins: 2
        radius: Theme.paddingMedium
        visible: action.highlighted || action.primary || action.overMap
        opacity: action.enabled ? 1 : 0.48
        color: action.highlighted || action.primary ? Style.selected(action.dark) : Style.surface(action.dark)
    }
    Label {
        id: caption
        anchors.centerIn: parent
        width: Math.max(0, parent.width - 2 * action.labelPadding)
        textFormat: Text.PlainText
        text: (action.symbol ? action.symbol + "  " : "") + action.text
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
        maximumLineCount: 2
        elide: Text.ElideRight
        font.pixelSize: Style.bodySize()
        font.weight: action.primary ? Font.Medium : Font.Normal
        opacity: action.enabled ? 1 : 0.65
        color: action.destructive ? Theme.errorColor
               : action.primary ? Style.actionInk(action.dark) : Style.ink(action.dark)
    }
}
