import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
Item {
    id: handle
    property bool expanded: false
    property bool available: true
    property real travel: 0
    signal resizeRequested(bool expanded)
    height: Theme.itemSizeSmall * 0.65
    Rectangle { anchors.centerIn:parent; width:Theme.itemSizeSmall*0.7; height:Math.max(5,Theme.paddingSmall*0.42); radius:height/2; color:Style.muted(Theme.colorScheme===Theme.LightOnDark) }
    MouseArea {
        anchors.fill:parent; enabled:handle.available; preventStealing:true
        property real startY:0
        Accessible.role:Accessible.Button
        Accessible.name:handle.expanded?appInfo.localized("cmf_ui_79"):appInfo.localized("cmf_ui_78")
        onPressed:{startY=mapToItem(null,mouse.x,mouse.y).y;handle.travel=0}
        onPositionChanged:if(pressed)handle.travel=startY-mapToItem(null,mouse.x,mouse.y).y
        onReleased:{var dy=handle.travel;handle.travel=0;if(Math.abs(dy)>Theme.paddingSmall)handle.resizeRequested(dy>0);else handle.resizeRequested(!handle.expanded)}
        onCanceled:handle.travel=0
    }
}
