import QtQuick 2.6
import Sailfish.Silica 1.0

Dialog {
    id: page
    property var record
    property string targetSubject
    property bool draft: false
    allowedOrientations: Orientation.All
    canAccept: !mangrove.busy && (draft || (mangrove.automatic && mangrove.online && mangrove.did && record.did === mangrove.did))
    onAccepted: {
        if (draft) mangrove.discard(record.subject)
        else mangrove.remove(targetSubject, record.root)
    }
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: body.height
        Column {
            id: body
            width: parent.width
            DialogHeader { acceptText: appInfo.localized("delete") }
            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                spacing: Theme.paddingMedium
                ReviewLabel { text: appInfo.localized(page.draft ? "rv_drafts" : "rv_public"); color: Theme.errorColor }
                ReviewLabel { text: page.record.name }
                StarRating { visible: stars > 0; stars: page.record.stars || 0 }
                ReviewLabel { text: page.record.opinion || "" }
            }
        }
        VerticalScrollDecorator {}
    }
}
