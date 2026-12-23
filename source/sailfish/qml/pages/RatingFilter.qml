import QtQuick 2.6
import Sailfish.Silica 1.0

SailNavPill {
    id: button
    property var sourceModel
    readonly property int minimum: sourceModel ? sourceModel.minimumStars : 0
    selected: minimum > 0
    iconSource: "image://theme/icon-m-favorite" + (selected ? "-selected" : "")
    text: selected ? minimum + (minimum < 5 ? "+" : "") : appInfo.localized("rv_rating")
    Accessible.name: appInfo.localized("rv_rating") + " · " + (selected ? text : appInfo.localized("rv_any"))
    onClicked: pageStack.push(picker)
    Component {
        id: picker
        Page {
            allowedOrientations: Orientation.All
            SilicaFlickable {
                anchors.fill: parent
                contentHeight: choices.height
                Column {
                    id: choices
                    width: parent.width
                    SailNavHeader { title: appInfo.localized("rv_rating") }
                    Repeater {
                        model: [0, 2, 3, 4, 5]
                        SailNavChoiceRow {
                            text: modelData ? modelData + (modelData < 5 ? "+" : "") : appInfo.localized("rv_any")
                            iconSource: modelData ? "image://theme/icon-m-favorite-selected" : ""
                            selected: modelData === button.sourceModel.minimumStars
                            onClicked: {
                                button.sourceModel.minimumStars = modelData
                                pageStack.pop()
                            }
                        }
                    }
                }
                VerticalScrollDecorator {}
            }
        }
    }
}
