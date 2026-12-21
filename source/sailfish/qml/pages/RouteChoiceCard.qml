import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
Rectangle {
    id: card
    property bool selected: false
    property string headline: ""
    property string timing: ""
    property string subtitle: ""
    property var badges: []
    property bool dark: Theme.colorScheme===Theme.LightOnDark
    signal chosen()
    height: Math.max(Theme.itemSizeSmall, cardColumn.height + 2 * Theme.paddingSmall)
    radius: Theme.paddingSmall
    color: selected ? Style.alpha(Theme.highlightColor, 0.12) : "transparent"
    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: Theme.paddingSmall
        width: Math.max(2, Theme.paddingSmall / 4)
        radius: width / 2
        visible: card.selected
        color: Theme.highlightColor
    }
    Column {
        id:cardColumn; x:Theme.paddingMedium; anchors.verticalCenter:parent.verticalCenter; width:parent.width-2*x; spacing:Theme.paddingSmall/2
        Row {
            width:parent.width; spacing:Theme.paddingSmall
            Label { width:parent.width-timeLabel.width-parent.spacing; text:card.headline; font.weight:Font.Medium; font.pixelSize:Theme.fontSizeSmall; color:Style.ink(card.dark); truncationMode:TruncationMode.Fade; textFormat:Text.PlainText }
            Label { id:timeLabel; width:Math.min(implicitWidth,parent.width*0.52); text:card.timing; font.pixelSize:Theme.fontSizeSmall; color:Style.muted(card.dark); truncationMode:TruncationMode.Fade; anchors.verticalCenter:parent.verticalCenter }
        }
        Flow {
            width:parent.width; visible:card.badges.length>0; spacing:Theme.paddingSmall/2
            Repeater {
                model:card.badges
                Rectangle {
                    id: badge
                    readonly property real iconSpace: badgeIcon.visible ? badgeIcon.width + Theme.paddingSmall/2 : 0
                    readonly property real durationSpace: badgeDuration.visible ? badgeDuration.width + Theme.paddingSmall/2 : 0
                    width: Math.min(cardColumn.width, badgeText.implicitWidth + 2*Theme.paddingSmall + iconSpace + durationSpace)
                    height: Math.max(Theme.iconSizeSmall,Theme.fontSizeSmall) + Theme.paddingSmall
                    radius: Theme.paddingSmall
                    color: modelData.color || Style.card(card.dark)
                    Row {
                        anchors.centerIn: parent; spacing: Theme.paddingSmall/2
                        CmfIcon { id:badgeIcon; visible:!!modelData.icon&&!modelData.color; name:modelData.icon||""; width:Theme.iconSizeSmall; height:width; anchors.verticalCenter:parent.verticalCenter }
                        Label {
                            id:badgeText
                            text:modelData.text||""
                            color:modelData.color?Style.lineInk(modelData.color):Style.muted(card.dark)
                            font.pixelSize:Theme.fontSizeSmall
                            truncationMode:TruncationMode.Fade
                            width:Math.max(0,Math.min(implicitWidth,badge.width-2*Theme.paddingSmall-badge.iconSpace-badge.durationSpace))
                            anchors.verticalCenter:parent.verticalCenter; textFormat:Text.PlainText
                        }
                        Label {
                            id:badgeDuration
                            text:modelData.duration ? "· " + modelData.duration : ""
                            visible:!!text
                            width:Math.min(implicitWidth,Math.max(0,cardColumn.width*0.6))
                            color:modelData.color?Style.lineInk(modelData.color):Style.muted(card.dark)
                            font.pixelSize:Theme.fontSizeSmall
                            font.weight:Font.DemiBold
                            truncationMode:TruncationMode.Fade
                            anchors.verticalCenter:parent.verticalCenter; textFormat:Text.PlainText
                        }
                    }
                }
            }
        }
        Label { width:parent.width; visible:!!card.subtitle; text:card.subtitle; font.pixelSize:Theme.fontSizeExtraSmall; color:Style.muted(card.dark); wrapMode:Text.Wrap; textFormat:Text.PlainText }
    }
    MouseArea { anchors.fill:parent; Accessible.role:Accessible.Button; Accessible.name:card.headline+" "+card.timing; onClicked:card.chosen() }
}
