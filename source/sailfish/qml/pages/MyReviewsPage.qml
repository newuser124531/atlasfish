import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Page {
    id: page
    allowedOrientations: Orientation.All
    property var mapPage
    property bool drafts: !mangrove.did
    property string expandedReview: ""
    property string loadedIdentity: ""
    onDraftsChanged: expandedReview = ""
    onStatusChanged: loadAccount()
    function loadAccount() {
        if (status !== PageStatus.Active || !mangrove.did || mangrove.busy ||
                !mangrove.automatic || !mangrove.online || loadedIdentity === mangrove.did) return
        loadedIdentity = mangrove.did
        drafts = false
        mangrove.refreshMine()
    }
    Connections {
        target: mangrove
        onChanged: {
            if (!mangrove.did) {
                page.loadedIdentity = ""
                page.expandedReview = ""
            }
            page.loadAccount()
        }
    }
    SilicaListView {
        id: list
        anchors.fill: parent
        model: page.drafts ? mangrove.drafts : mangrove.published
        PullDownMenu {
            MenuItem {
                visible: !!mangrove.did
                enabled: mangrove.online && !mangrove.busy
                text: appInfo.localized("cmf_link_mapcomplete")
                onClicked: Qt.openUrlExternally("https://signer.mangrove.reviews/mapcomplete")
            }
        }
        header: Column {
            width: list.width
            spacing: Theme.paddingSmall
            SailNavHeader { title: appInfo.localized("rv_mine") }
            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                spacing: Theme.paddingSmall
                Row {
                    width: parent.width
                    visible: !!mangrove.did || mangrove.locked
                    spacing: Theme.paddingSmall
                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(0, parent.width - logout.width -
                                        (refresh.visible ? refresh.width : 0) - 2 * parent.spacing)
                        text: mangrove.account
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: Theme.highlightColor
                        font.pixelSize: Style.detailSize()
                    }
                    SailNavPill {
                        id: logout
                        subtle: true
                        enabled: !mangrove.busy
                        text: appInfo.localized("logout")
                        onClicked: mangrove.logout()
                    }
                    IconButton {
                        id: refresh
                        visible: !!mangrove.did
                        width: Theme.itemSizeSmall
                        height: Theme.itemSizeSmall
                        enabled: !mangrove.busy && mangrove.automatic && mangrove.online
                        icon.source: "image://theme/icon-m-refresh"
                        Accessible.name: appInfo.localized("rv_refresh")
                        onClicked: { page.drafts = false; mangrove.refreshMine() }
                    }
                }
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
                ReviewLabel { text: mangrove.automatic ? "" : appInfo.localized("rv_enable"); secondary: true }
                ReviewStatus {}
                Row {
                    width: parent.width
                    spacing: Theme.paddingSmall
                    SailNavPill {
                        width: (parent.width-parent.spacing)/2
                        subtle: true
                        selected: !page.drafts
                        text: appInfo.localized("rv_public")
                        onClicked: page.drafts = false
                    }
                    SailNavPill {
                        width: (parent.width-parent.spacing)/2
                        subtle: true
                        selected: page.drafts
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
            MyReviewRow {
                id: entry
                readonly property string rowKey: page.drafts ? "draft:" + record.subject : record.root
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                record: modelData
                draft: page.drafts
                expanded: page.expandedReview === rowKey
                mapPage: page.mapPage
                onToggle: page.expandedReview = expanded ? "" : rowKey
            }
        }
        VerticalScrollDecorator {}
    }
}
