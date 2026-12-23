import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

BackgroundItem {
    id: row
    property alias text: caption.text
    property alias iconSource: leading.source
    property bool selected
    Accessible.name: text
    Accessible.role: Accessible.RadioButton
    Accessible.checked: selected
    width: parent.width
    height: Math.max(Theme.itemSizeSmall, caption.implicitHeight + 2 * Theme.paddingSmall)

    Label {
        id: caption
        anchors.left: leading.visible ? leading.right : parent.left
        anchors.leftMargin: leading.visible ? Theme.paddingSmall : Theme.horizontalPageMargin
        anchors.right: mark.left
        anchors.rightMargin: Theme.paddingMedium
        anchors.verticalCenter: parent.verticalCenter
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        font.pixelSize: Style.bodySize()
        color: row.selected || row.highlighted ? Theme.highlightColor : Theme.primaryColor
    }

    Icon {
        id: leading
        anchors.left: parent.left
        anchors.leftMargin: Theme.horizontalPageMargin
        anchors.verticalCenter: parent.verticalCenter
        visible: source.toString() !== ""
        width: Theme.iconSizeSmall
        height: width
        color: caption.color
    }

    Icon {
        id: mark
        anchors.right: parent.right
        anchors.rightMargin: Theme.horizontalPageMargin
        anchors.verticalCenter: parent.verticalCenter
        width: Theme.iconSizeSmall
        height: width
        visible: row.selected
        source: "image://theme/icon-s-accept"
        color: Theme.highlightColor
    }
}
