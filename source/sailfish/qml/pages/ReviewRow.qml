import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Column {
    id: row
    property var record
    property bool personal: false
    property bool draft: false
    property var mapPage
    readonly property string targetSubject: personal ? record.subject : mangrove.subject
    readonly property bool owned: !!mangrove.did && mangrove.canManage(record)
    spacing: Theme.paddingSmall
    Rectangle { height: 1; width: parent.width; color: Theme.secondaryColor; opacity: 0.2 }
    ReviewLabel {
        text: row.personal ? row.record.name : (row.record.author || "")
        color: Theme.highlightColor
        font.weight: Font.Medium
    }
    Flow {
        width: parent.width
        spacing: Theme.paddingMedium
        StarRating { stars: row.record.stars || 0; visible: stars > 0 }
        Label {
            textFormat: Text.PlainText
            font.pixelSize: Style.detailSize()
            text: row.record.time ? Qt.formatDate(new Date(row.record.time * 1000), Qt.DefaultLocaleShortDate) : (row.record.date || "")
            color: Theme.secondaryColor
        }
    }
    ReviewLabel { text: row.record.opinion || "" }
    ReviewLabel {
        secondary: true
        text: row.draft ? "" : ("Mangrove" + (row.record.license ? " · " + row.record.license : ""))
    }
    SailNavAction {
        visible: !row.draft && !!row.record.signature
        primary: false
        compact: true
        text: appInfo.localized("cmf_ui_47")
        onClicked: Clipboard.text = "https://api.mangrove.reviews/review/" + row.record.signature
    }
    Flow {
        width: parent.width
        spacing: Theme.paddingSmall
        SailNavAction {
            visible: !!row.record.opinion
            primary: false
            compact: true
            text: appInfo.localized("cmf_ui_48")
            onClicked: Clipboard.text = row.record.opinion
        }
        SailNavAction {
            visible: row.personal
            primary: false
            compact: true
            text: appInfo.localized("search_show_on_map")
            onClicked: {
                var sub = row.record.subject
                pageStack.pop(row.mapPage, PageStackAction.Immediate)
                mangrove.locate(sub)
            }
        }
        SailNavAction {
            visible: row.draft || row.owned
            compact: true
            text: row.draft && row.record.stars >= 1 && mangrove.automatic
                  ? appInfo.localized("edit") + " · " + appInfo.localized("rv_publish")
                  : appInfo.localized("edit")
            onClicked: pageStack.push(Qt.resolvedUrl("ReviewEditor.qml"), {
                subject: row.targetSubject, reviewRoot: row.draft ? "" : row.record.root
            })
        }
        SailNavAction {
            visible: row.draft || row.owned
            enabled: !mangrove.busy && (row.draft || (mangrove.automatic && mangrove.online))
            compact: true
            destructive: true
            primary: false
            text: appInfo.localized("delete")
            onClicked: pageStack.push(Qt.resolvedUrl("ReviewDelete.qml"), { record: row.record, draft: row.draft, targetSubject: row.targetSubject })
        }
    }
    Item { width: 1; height: Theme.paddingSmall }
}
