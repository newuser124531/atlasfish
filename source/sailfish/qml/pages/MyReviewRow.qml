import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
import "notices.js" as Toast

Column {
    id: row
    property var record
    property var mapPage
    property bool draft: false
    property bool expanded: false
    readonly property bool editable: draft || (!!mangrove.did && mangrove.canManage(record))
    readonly property string title: (record.name || record.subject || "").replace(/[\r\n\u2028\u2029]/g, " ")
    readonly property string date: record.time ? Qt.formatDate(new Date(record.time * 1000), Qt.DefaultLocaleShortDate) : ""
    readonly property string rating: record.stars > 0
                                     ? Number(record.stars).toLocaleString(Qt.locale(), "f", record.stars % 1 ? 1 : 0)
                                     : ""
    signal toggle()

    Rectangle { width: parent.width; height: 1; color: Theme.secondaryColor; opacity: 0.18 }
    BackgroundItem {
        id: summary
        width: parent.width
        height: Math.max(Theme.itemSizeSmall, dateLabel.implicitHeight + 2 * Theme.paddingSmall)
        Accessible.name: [row.title, row.rating ? row.rating + " / 5" : "", row.date]
                         .filter(function(part) { return part.length > 0 }).join(", ")
        Accessible.role: Accessible.Button
        onClicked: row.toggle()
        Label {
            anchors.left: parent.left
            anchors.right: details.left
            anchors.rightMargin: Theme.paddingMedium
            anchors.verticalCenter: parent.verticalCenter
            text: row.title
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.pixelSize: Style.detailSize()
            color: summary.highlighted || row.expanded ? Theme.highlightColor : Theme.primaryColor
        }
        Row {
            id: details
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.paddingMedium
            Row {
                visible: row.rating.length > 0
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.paddingSmall / 2
                Label {
                    text: row.rating
                    color: Theme.highlightColor
                    font.pixelSize: Style.detailSize()
                }
                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.iconSizeSmall
                    height: width
                    sourceSize: Qt.size(width, height)
                    source: "image://theme/icon-m-favorite-selected"
                    color: Theme.highlightColor
                }
            }
            Label {
                id: dateLabel
                text: row.date
                visible: text.length > 0
                color: Theme.secondaryColor
                font.pixelSize: Style.detailSize()
            }
        }
    }

    Row {
        anchors.right: parent.right
        visible: row.expanded
        Repeater {
            model: [
                { label: "cmf_ui_47", icon: "link", available: !row.draft && !!row.record.signature },
                { label: "search_show_on_map", icon: "location", available: !!row.mapPage && row.record.mappable !== false },
                { label: "edit", icon: "edit", available: row.editable && !mangrove.busy },
                { label: "delete", icon: "delete", available: row.editable && !mangrove.busy &&
                   (row.draft || (mangrove.online)) }
            ]
            IconButton {
                width: Math.min(Theme.itemSizeSmall, row.width / 4)
                height: Theme.itemSizeSmall
                visible: index !== 0 || !row.draft
                enabled: modelData.available
                icon.source: "image://theme/icon-m-" + modelData.icon
                icon.color: index === 3 && enabled ? Theme.errorColor : Theme.primaryColor
                Accessible.name: appInfo.localized(modelData.label)
                onClicked: {
                    if (index === 0) {
                        Clipboard.text = "https://api.mangrove.reviews/review/" + row.record.signature
                    } else if (index === 1) {
                        if (mangrove.locate(row.record.subject))
                            pageStack.pop(row.mapPage, PageStackAction.Immediate)
                        else
                            Toast.showLong(qsTr("Place not found in downloaded maps."))
                    } else if (index === 2) {
                        pageStack.push(Qt.resolvedUrl("ReviewEditor.qml"), {
                            subject: row.record.subject, reviewRoot: row.draft ? "" : row.record.root
                        })
                    } else {
                        pageStack.push(Qt.resolvedUrl("ReviewDelete.qml"), {
                            record: row.record, draft: row.draft, targetSubject: row.record.subject
                        })
                    }
                }
            }
        }
    }
}
