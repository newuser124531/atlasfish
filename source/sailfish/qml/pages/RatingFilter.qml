import QtQuick 2.6
import Sailfish.Silica 1.0

SailNavAction {
    id: button
    property var sourceModel
    compact: true
    primary: sourceModel.minimumStars > 0
    text: primary ? sourceModel.minimumStars + (sourceModel.minimumStars < 5 ? "+ ★" : " ★") : "☆"
    Accessible.name: appInfo.localized("rv_any") + " · " + text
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
                    SailNavHeader { title: appInfo.localized("rv_reviews") }
                    Repeater {
                        model: [0, 2, 3, 4, 5]
                        SailNavChoiceRow {
                            text: modelData ? modelData + (modelData < 5 ? "+ ★" : " ★") : appInfo.localized("rv_any")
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
