import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page
    allowedOrientations: Orientation.All
    property var mapPage
    property bool drafts: !mangrove.did
    Component.onCompleted: if (mangrove.did && mangrove.automatic) mangrove.refreshMine()
    SilicaListView {
        id: list
        anchors.fill: parent
        model: page.drafts ? mangrove.drafts : mangrove.published
        header: Column {
            width: list.width
            spacing: Theme.paddingMedium
            SailNavHeader { title: appInfo.localized("rv_mine") }
            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                spacing: Theme.paddingMedium
                ReviewLabel { text: mangrove.account; color: Theme.highlightColor }
                ReviewLabel {
                    text: mangrove.linked ? appInfo.localized("cmf_link_connected") : ""
                    secondary: true
                }
                Flow {
                    width: parent.width
                    spacing: Theme.paddingSmall
                    SailNavAction {
                        visible: !mangrove.did && !mangrove.waiting
                        enabled: !mangrove.busy && mangrove.automatic && mangrove.online
                        text: appInfo.localized(mangrove.locked ? "cmf_link_resume" : "rv_login")
                        width: parent.width
                        onClicked: {
                            if (mangrove.locked) mangrove.login()
                            else pageStack.push(Qt.resolvedUrl("ReviewLoginPage.qml"))
                        }
                    }
                    SailNavAction {
                        visible: !!mangrove.did || mangrove.locked
                        primary: false
                        enabled: !mangrove.busy
                        text: appInfo.localized("logout")
                        onClicked: mangrove.logout()
                    }
                    SailNavAction {
                        visible: !!mangrove.did
                        enabled: !mangrove.busy && mangrove.automatic && mangrove.online
                        text: appInfo.localized("rv_refresh")
                        onClicked: { page.drafts = false; mangrove.refreshMine() }
                    }
                }
                ReviewLabel { text: mangrove.automatic ? "" : appInfo.localized("rv_enable"); secondary: true }
                ReviewStatus {}
                Row {
                    width: parent.width
                    spacing: Theme.paddingSmall
                    SailNavAction {
                        width: (parent.width-parent.spacing)/2
                        primary: !page.drafts
                        text: appInfo.localized("rv_public")
                        onClicked: { page.drafts = false; mangrove.refreshMine() }
                    }
                    SailNavAction {
                        width: (parent.width-parent.spacing)/2
                        primary: page.drafts
                        text: appInfo.localized("rv_drafts") + " (" + mangrove.drafts.length + ")"
                        onClicked: page.drafts = true
                    }
                }
                ReviewLabel { text: !list.count && !mangrove.busy ? appInfo.localized("rv_empty") : ""; secondary: true }
            }
        }
        delegate: Item {
            width: list.width
            height: entry.height
            ReviewRow {
                id: entry
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                record: modelData
                personal: true
                draft: page.drafts
                mapPage: page.mapPage
            }
        }
        VerticalScrollDecorator {}
    }
}
