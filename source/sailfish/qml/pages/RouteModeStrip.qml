import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
Item {
    id:strip
    property var modes: []
    property int selected: -1
    property bool dark: Theme.colorScheme===Theme.LightOnDark
    signal picked(int mode)
    height: Math.max(Theme.itemSizeSmall, Theme.iconSizeSmallPlus + labelMetrics.height + 2 * Theme.paddingSmall)
    FontMetrics { id: labelMetrics; font.family: Theme.fontFamily; font.pixelSize: Style.detailSize() }
    Row {
        anchors.fill:parent; spacing:Theme.paddingSmall/2
        Repeater {
            model:strip.modes
            Rectangle {
                id: modeButton
                width:Math.max(0,(strip.width-(strip.modes.length-1)*Theme.paddingSmall/2)/Math.max(1,strip.modes.length))
                height:strip.height; radius:Theme.paddingMedium
                color:tap.pressed || activeFocus ? Style.selected(strip.dark) : "transparent"
                activeFocusOnTab: enabled
                Accessible.name: modelData.title
                Accessible.role: Accessible.RadioButton
                Accessible.checked: strip.selected === modelData.mode
                Accessible.onPressAction: if (enabled) strip.picked(modelData.mode)
                Keys.onReturnPressed: strip.picked(modelData.mode)
                Keys.onEnterPressed: strip.picked(modelData.mode)
                Keys.onSpacePressed: strip.picked(modelData.mode)
                Column {
                    anchors.centerIn:parent; spacing:Theme.paddingSmall / 3
                    CmfIcon { anchors.horizontalCenter:parent.horizontalCenter; name:modelData.icon; selected:strip.selected===modelData.mode; width:Theme.iconSizeSmallPlus; height:width }
                    Text { width:Math.max(0,modeButton.width-Theme.paddingSmall); horizontalAlignment:Text.AlignHCenter; elide:Text.ElideRight; anchors.horizontalCenter:parent.horizontalCenter; text:modelData.title; font.family:Theme.fontFamily; font.pixelSize:Style.detailSize(); font.weight:strip.selected===modelData.mode?Font.Medium:Font.Normal; color:strip.selected===modelData.mode?Style.accent(strip.dark):Style.ink(strip.dark) }
                }
                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: strip.selected === modelData.mode
                    width: Theme.iconSizeSmall
                    height: Math.max(2, Theme.paddingSmall / 5)
                    radius: height / 2
                    color: Theme.highlightColor
                }
                MouseArea { id:tap; anchors.fill:parent; onClicked:strip.picked(modelData.mode) }
            }
        }
    }
}
