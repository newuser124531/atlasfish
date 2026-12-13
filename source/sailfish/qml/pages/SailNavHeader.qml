import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
Item {
    id: header
    property string title: ""
    property string description: ""
    property real leftMargin: Theme.horizontalPageMargin
    property real rightMargin: Theme.horizontalPageMargin
    readonly property bool dark: Theme.colorScheme === Theme.LightOnDark
    readonly property var owningPage: {
        var item = header.parent
        while (item) {
            if (typeof item.cutoutMode !== "undefined" && typeof item.orientation !== "undefined")
                return item
            item = item.parent
        }
        return null
    }
    readonly property real notchInset: {
        if (owningPage && owningPage.orientation !== Orientation.Portrait)
            return 0
        var cutout = Screen.topCutout
        return cutout ? Math.max(0, Number(cutout.height) || 0) : 0
    }
    width: parent.width
    height: notchInset + Math.max(Theme.itemSizeLarge, heading.height + 2*Theme.paddingLarge)
    Column {
        id: heading
        anchors.left: parent.left; anchors.leftMargin: header.leftMargin
        anchors.right: parent.right; anchors.rightMargin: header.rightMargin
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: header.notchInset / 2
        spacing: Theme.paddingSmall/2
        Label { width: parent.width; text: header.title; color: Style.ink(header.dark); font.pixelSize: Theme.fontSizeLarge; font.weight: Font.DemiBold; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignLeft; textFormat: Text.PlainText }
        Label { width: parent.width; visible: !!header.description; text: header.description; color: Style.muted(header.dark); font.pixelSize: Theme.fontSizeSmall; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignLeft; textFormat: Text.PlainText }
    }
}
