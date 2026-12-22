import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Label {
    property bool secondary: false
    width: parent.width
    textFormat: Text.PlainText
    wrapMode: Text.Wrap
    visible: text.length > 0
    font.pixelSize: secondary ? Style.detailSize() : Style.bodySize()
    color: secondary ? Theme.secondaryColor : Theme.primaryColor
}
