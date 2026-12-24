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
                onClicked: Remorse.popupAction(page, appInfo.localized("logout"), function() {
                    errorLabel.text = ""
                    osmAccount.logout()
                })
            }
        }

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            SailNavHeader {
                title: appInfo.localized("osm_account")
            }

            PageLabel {
                visible: !osmAccount.loggedIn && osmAccount.canUnlock && text !== ""
                text: osmAccount.userName
                textFormat: Text.PlainText
                color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
            }
            PageLabel {
                visible: !osmAccount.busy && osmAccount.canLinkReviews && mangrove.online &&
                         !mangrove.locked && !mangrove.linked
                text: appInfo.localized("cmf_link_consent")
                font.pixelSize: Style.detailSize()
                color: Theme.secondaryHighlightColor
            }
            PageLabel {
                visible: !osmAccount.loggedIn && !osmAccount.busy && osmAccount.pendingEdits > 0
                text: qsTr("Pending edits may be uploaded.")
                font.pixelSize: Style.detailSize()
            }
            PageLabel {
                id: errorLabel
                visible: text !== ""
                textFormat: Text.PlainText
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
                    enabled: !mangrove.busy
                    text: osmAccount.canUnlock ? qsTr("Unlock OpenStreetMap") : appInfo.localized("login_osm")
                    onClicked: {
                        errorLabel.text = ""
                        osmAccount.loginInBrowser()
                    }
                }
                BusyIndicator {
                    anchors.centerIn: parent
                    size: BusyIndicatorSize.Medium
                    running: osmAccount.busy && !osmAccount.waitingForBrowser
                }
                Button {
                    anchors.centerIn: parent
                    visible: osmAccount.waitingForBrowser
                    text: appInfo.localized("cancel")
                    onClicked: osmAccount.cancelBrowserLogin()
                }
            }
            PageLabel {
                visible: osmAccount.waitingForBrowser
                text: qsTr("Waiting for OpenStreetMap…")
                font.pixelSize: Style.detailSize()
            }
            MenuRow {
                visible: osmAccount.loggedIn && !mangrove.busy && ((!mangrove.did && mangrove.locked) ||
                         (!mangrove.linked && osmAccount.canLinkReviews))
                enabled: !osmAccount.busy && !mangrove.waiting && mangrove.online
                icon: "image://theme/icon-m-favorite"
                text: mangrove.locked ? appInfo.localized("cmf_link_resume") : appInfo.localized("cmf_link_connect")
                onClicked: {
                    errorLabel.text = ""
                    osmAccount.loginInBrowser()
                }
            }
            MenuRow {
                visible: osmAccount.loggedIn && !!mangrove.did && mangrove.linked
                enabled: mangrove.online && !mangrove.busy
                icon: "image://theme/icon-m-link"
                text: appInfo.localized("cmf_link_mapcomplete")
                onClicked: Qt.openUrlExternally("https://signer.mangrove.reviews/mapcomplete")
            }
            ReviewStatus {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: osmAccount.loggedIn && (mangrove.waiting ||
                         ((!mangrove.did || !mangrove.linked) && (mangrove.busy || !!mangrove.message)))
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !osmAccount.loggedIn && !osmAccount.storedSession && !osmAccount.busy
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
                    icon: "image://theme/icon-m-website"
                    text: appInfo.localized("editor_more_about_osm")
                    onClicked: Qt.openUrlExternally(appInfo.localized("osm_wiki_about_url"))
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
