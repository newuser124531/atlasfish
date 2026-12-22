import QtQuick 2.6
import Sailfish.Silica 1.0

// Opening this page never starts authorisation. Both choices need a tap.
Page {
    id: page
    allowedOrientations: Orientation.All
    readonly property bool connected: !!mangrove.did
    readonly property bool pending: mangrove.waiting || mangrove.busy
    readonly property bool available: mangrove.automatic && mangrove.online && !pending
    property string editorError: ""
    backNavigation: !pending

    Connections {
        target: osmAccount
        onLoginFailed: page.editorError = message
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: body.height + Theme.paddingLarge
        Column {
            id: body
            width: parent.width
            SailNavHeader { title: appInfo.localized("rv_mine") }
            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                spacing: Theme.paddingMedium
                ReviewLabel {
                    color: Theme.highlightColor
                    text: page.connected ? mangrove.account : osmAccount.loggedIn ? osmAccount.userName : ""
                }
                ReviewLabel {
                    visible: !page.connected && osmAccount.canLinkReviews
                    text: appInfo.localized("cmf_link_consent")
                }
                ReviewLabel {
                    visible: !page.connected && osmAccount.canLinkReviews
                    secondary: true
                    text: appInfo.localized(osmAccount.loggedIn ? "cmf_link_existing" : "cmf_link_edits")
                }
                SailNavAction {
                    width: parent.width
                    visible: !page.connected && !page.pending && osmAccount.canLinkReviews
                    enabled: page.available && !osmAccount.busy && !mangrove.locked
                    text: appInfo.localized("cmf_link_connect")
                    onClicked: {
                        page.editorError = ""
                        osmAccount.loginWithReviews()
                    }
                }
                ReviewLabel {
                    text: !page.connected && !page.pending ? appInfo.localized("cmf_link_separate_help") : ""
                    secondary: true
                }
                SailNavAction {
                    width: parent.width
                    visible: !page.connected && !page.pending
                    enabled: page.available
                    primary: !osmAccount.canLinkReviews
                    text: appInfo.localized(mangrove.locked ? "cmf_link_resume" : "cmf_link_separate")
                    onClicked: {
                        page.editorError = ""
                        mangrove.login()
                    }
                }
                ReviewLabel { text: page.editorError; color: Theme.errorColor }
                ReviewStatus {}
                SailNavAction {
                    width: parent.width
                    visible: !page.pending
                    primary: page.connected
                    text: appInfo.localized(page.connected ? "cmf_ui_17" : "cancel")
                    onClicked: pageStack.pop()
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
