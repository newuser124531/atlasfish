import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
BackgroundItem {
    id:item
    property string title:""
    property string detail:""
    readonly property bool dark:Theme.colorScheme===Theme.LightOnDark
    Accessible.name: title + (detail ? ", " + detail : "")
    Accessible.role: Accessible.Button
    width:parent.width
    height:Math.max(Theme.itemSizeLarge,contents.height+2*Theme.paddingMedium)
    Rectangle { anchors.fill:parent; anchors.leftMargin:Theme.horizontalPageMargin; anchors.rightMargin:Theme.horizontalPageMargin; anchors.topMargin:2; anchors.bottomMargin:2; radius:Theme.paddingSmall; color:Style.card(item.dark); opacity:item.highlighted?0.65:1 }
    Column { id:contents; x:Theme.horizontalPageMargin+Theme.paddingMedium; width:Math.max(0,parent.width-2*(Theme.horizontalPageMargin+Theme.paddingMedium)-Theme.iconSizeMedium-Theme.paddingSmall); anchors.verticalCenter:parent.verticalCenter; spacing:Theme.paddingSmall/2
        Label { width:parent.width; text:item.title; color:Style.ink(item.dark); font.pixelSize:Theme.fontSizeMedium; font.weight:Font.Medium; wrapMode:Text.Wrap; textFormat:Text.PlainText }
        Label { width:parent.width; visible:item.detail!==""; text:item.detail; color:Style.muted(item.dark); font.pixelSize:Theme.fontSizeSmall; wrapMode:Text.Wrap; textFormat:Text.PlainText }
    }
    Label { anchors.right:parent.right; anchors.rightMargin:Theme.horizontalPageMargin+Theme.paddingMedium; anchors.verticalCenter:parent.verticalCenter; width:Theme.iconSizeMedium; horizontalAlignment:Text.AlignHCenter; text:item.LayoutMirroring.enabled?"‹":"›"; font.pixelSize:Theme.fontSizeLarge; color:Style.muted(item.dark) }
}
