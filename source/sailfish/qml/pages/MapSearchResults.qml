import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Rectangle {
    id: sheet
    property var searchModel
    property bool expanded: true
    property real maximumListHeight
    readonly property int resultCount: results.count
    readonly property bool dark: Theme.colorScheme === Theme.LightOnDark
    signal resultPicked(int row)

    radius: Theme.paddingLarge
    color: Style.surface(dark)
    border.color: Style.outline(dark)
    border.width: 1
    height: toggle.height + results.height + (results.height ? Theme.paddingSmall : 0)

    BackgroundItem {
        id: toggle
        x: Theme.paddingSmall
        width: parent.width - 2 * x
        height: Theme.itemSizeSmall
        Accessible.name: appInfo.localized("cmf_map_results")
        Accessible.role: Accessible.Button
        onClicked: sheet.expanded = !sheet.expanded

        Label {
            anchors.left: parent.left
            anchors.leftMargin: Theme.paddingMedium
            anchors.right: arrow.left
            anchors.rightMargin: Theme.paddingSmall
            anchors.verticalCenter: parent.verticalCenter
            text: appInfo.localized("cmf_map_results")
            color: toggle.highlighted ? Style.accent(sheet.dark) : Theme.primaryColor
            font.pixelSize: Theme.fontSizeSmall
            truncationMode: TruncationMode.Fade
        }

        Icon {
            id: arrow
            anchors.right: parent.right
            anchors.rightMargin: Theme.paddingMedium
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.iconSizeSmallPlus
            height: width
            source: sheet.expanded ? "image://theme/icon-m-down" : "image://theme/icon-m-up"
        }
    }

    SilicaListView {
        id: results
        anchors.top: toggle.bottom
        x: Theme.paddingSmall
        width: parent.width - 2 * x
        height: sheet.expanded ? Math.min(sheet.maximumListHeight, count * Theme.itemSizeSmall) : 0
        clip: true
        model: sheet.searchModel
        boundsBehavior: Flickable.StopAtBounds

        delegate: ListItem {
            width: results.width
            contentHeight: Theme.itemSizeSmall
            onClicked: sheet.resultPicked(index)

            Label {
                id: distance
                anchors.right: parent.right
                anchors.rightMargin: Theme.paddingMedium
                anchors.verticalCenter: parent.verticalCenter
                text: model.distance
                color: Style.accent(sheet.dark)
                font.pixelSize: Theme.fontSizeExtraSmall
            }

            Column {
                anchors.left: parent.left
                anchors.leftMargin: Theme.paddingMedium
                anchors.right: distance.left
                anchors.rightMargin: distance.text ? Theme.paddingMedium : 0
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    width: parent.width
                    text: model.name
                    textFormat: Text.StyledText
                    color: Theme.primaryColor
                    font.pixelSize: Theme.fontSizeSmall
                    font.italic: model.suggest
                    truncationMode: TruncationMode.Fade
                }
                Label {
                    width: parent.width
                    visible: !!text
                    text: model.address || model.description
                    textFormat: model.address ? Text.StyledText : Text.PlainText
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                    truncationMode: TruncationMode.Fade
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
