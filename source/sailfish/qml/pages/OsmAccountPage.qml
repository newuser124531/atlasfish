// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Page {
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    id: page

    allowedOrientations: Orientation.All

    Connections {
        target: osmAccount
        onLoginFailed: errorLabel.text = message
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            visible: osmAccount.loggedIn || osmAccount.storedSession

            MenuItem {
                text: appInfo.localized("logout")
                enabled: !osmAccount.busy && !mangrove.busy
                onClicked: Remorse.popupAction(page, appInfo.localized("logout"), function() { osmAccount.logout() })
            }
        }

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            SailNavHeader {
                title: appInfo.localized(osmAccount.loggedIn ? "osm_account" : "login")
            }

            PageLabel {
                visible: !osmAccount.loggedIn
                text: appInfo.localized("login_to_make_edits_visible")
                color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
            }
            PageLabel {
                visible: !osmAccount.loggedIn
                text: appInfo.localized("login_osm_presentation")
                font.pixelSize: Style.detailSize()
                color: Theme.secondaryHighlightColor
            }
            PageLabel {
                id: errorLabel
                visible: text !== ""
                color: Theme.errorColor
            }
            // The browser returns to the app when done.
            Item {
                width: parent.width
                height: loginButton.height
                visible: !osmAccount.loggedIn

                Button {
                    id: loginButton
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: !osmAccount.busy
                    text: osmAccount.storedSession ? appInfo.localized("login") : appInfo.localized("login_osm")
                    onClicked: {
                        errorLabel.text = ""
                        osmAccount.loginInBrowser()
                    }
                }
                BusyIndicator {
                    anchors.centerIn: parent
                    size: BusyIndicatorSize.Medium
                    running: osmAccount.busy
                }
            }
            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: mangrove.automatic && (mangrove.linked ||
                         (osmAccount.canLinkReviews && !mangrove.did && !mangrove.locked))
                ReviewLabel {
                    text: mangrove.linked ? appInfo.localized("cmf_link_connected") : ""
                    secondary: true
                }
                SailNavAction {
                    width: parent.width
                    visible: !mangrove.linked
                    enabled: !osmAccount.busy && !mangrove.busy && !mangrove.waiting && mangrove.online
                    primary: false
                    text: appInfo.localized("cmf_link_connect")
                    onClicked: {
                        errorLabel.text = ""
                        pageStack.push(Qt.resolvedUrl("ReviewLoginPage.qml"))
                    }
                }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: !osmAccount.loggedIn
                horizontalAlignment: Text.AlignHCenter
                text: appInfo.localized("no_osm_account")
                color: Theme.secondaryHighlightColor
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !osmAccount.loggedIn
                text: appInfo.localized("register_at_openstreetmap")
                onClicked: Qt.openUrlExternally(osmAccount.registrationUrl)
            }

            Column {
                width: parent.width
                visible: osmAccount.loggedIn

                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    text: osmAccount.userName
                    textFormat: Text.PlainText
                    font.pixelSize: Style.titleSize()
                    color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
                    truncationMode: TruncationMode.Fade
                }
                DetailItem {
                    label: appInfo.localized("editor_profile_changes")
                    value: osmAccount.changesets >= 0 ? osmAccount.changesets : "—"
                }
                DetailItem {
                    label: appInfo.localized("editor_pending_edits")
                    value: osmAccount.pendingEdits
                }
                DetailItem {
                    visible: !isNaN(osmAccount.lastUpload.getTime())
                    label: appInfo.localized("last_upload")
                    value: Format.formatDate(osmAccount.lastUpload, Formatter.DurationElapsed)
                }
                BusyIndicator {
                    anchors.horizontalCenter: parent.horizontalCenter
                    size: BusyIndicatorSize.Small
                    running: osmAccount.busy
                    visible: running
                }
                MenuRow {
                    visible: osmAccount.userName !== ""
                    icon: "image://theme/icon-m-website"
                    text: appInfo.localized("editor_osm_history")
                    onClicked: Qt.openUrlExternally(osmAccount.historyUrl)
                }
                MenuRow {
                    visible: osmAccount.userName !== ""
                    icon: "image://theme/icon-m-note"
                    text: appInfo.localized("editor_osm_notes")
                    onClicked: Qt.openUrlExternally(osmAccount.notesUrl)
                }
                MenuRow {
                    icon: "../../icons/help/ic_openstreetmap.svg"
                    text: appInfo.localized("editor_more_about_osm")
                    onClicked: Qt.openUrlExternally(appInfo.localized("osm_wiki_about_url"))
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
