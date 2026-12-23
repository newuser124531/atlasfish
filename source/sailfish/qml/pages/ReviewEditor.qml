import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Page {
    id: page
    allowedOrientations: Orientation.All
    property string subject
    property string reviewRoot: ""
    property real score: 0
    property bool initialised: false
    property bool dirty: false
    property bool saved: true
    property bool sending: false
    property bool otherAccount: !!owner && !!mangrove.did && owner !== mangrove.did
    property string place
    property string owner
    property bool editing: false
    property string license
    backNavigation: !sending && (!dirty || saved)
    Component.onCompleted: {
        var row = mangrove.editor(subject, reviewRoot)
        place = row.name || ""
        owner = row.did || ""
        editing = !!row.root
        license = row.license || "CC-BY-4.0"
        score = row.stars || 0
        opinion.text = row.opinion || ""
        nickname.text = row.author || ""
        initialised = true
    }
    function remember() {
        if (!initialised || otherAccount) return
        dirty = true
        saved = false
        autosave.restart()
    }
    function store() {
        autosave.stop()
        saved = mangrove.save(subject, score, opinion.text, nickname.text, reviewRoot)
        if (saved) {
            dirty = false
            owner = mangrove.editor(subject, reviewRoot).did || ""
        }
        return saved
    }
    onStatusChanged: if (status === PageStatus.Deactivating && dirty) store()
    Timer { id: autosave; interval: 400; onTriggered: page.store() }
    Connections {
        target: Qt.application
        onActiveChanged: if (!Qt.application.active && page.dirty) page.store()
    }
    Connections {
        target: mangrove
        onSubmitted: if (subject === page.subject && page.sending && page.status === PageStatus.Active) {
            page.sending = false
            pageStack.pop()
        }
        onChanged: if (!mangrove.busy && !mangrove.waiting && page.sending) resetSending.restart()
    }
    Timer { id: resetSending; interval: 1; onTriggered: page.sending = false }
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: body.height + Theme.paddingLarge
        Column {
            id: body
            width: parent.width
            spacing: Theme.paddingMedium
            SailNavHeader { title: appInfo.localized(page.editing ? "edit" : "rv_write") }
            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                spacing: Theme.paddingSmall
                ReviewLabel { text: page.place; color: Theme.highlightColor }
                Row {
                    width: parent.width
                    Repeater {
                        model: 5
                        IconButton {
                            width: parent.width/5
                            height: Math.max(Theme.itemSizeSmall, Theme.iconSizeMedium + Theme.paddingMedium)
                            enabled: !page.sending && !page.otherAccount
                            icon.source: "image://theme/icon-m-favorite" + (page.score >= index + 1 ? "-selected" : "")
                            icon.color: page.score >= index + 1 ? Theme.highlightColor : Theme.secondaryColor
                            Accessible.name: (index + 1) + " / 5"
                            onClicked: { page.score = index + 1; page.remember() }
                        }
                    }
                }
                Row {
                    width: parent.width
                    spacing: Theme.paddingSmall / 2
                    Icon {
                        visible: page.score > 0
                        width: Theme.iconSizeSmall
                        height: width
                        anchors.verticalCenter: scoreLabel.verticalCenter
                        source: "image://theme/icon-m-favorite-selected"
                        color: Theme.secondaryColor
                    }
                    ReviewLabel {
                        id: scoreLabel
                        width: parent.width - (page.score > 0 ? Theme.iconSizeSmall + parent.spacing : 0)
                        text: page.score ? page.score.toLocaleString(Qt.locale(), "f", 1) : appInfo.localized("rv_stars")
                        secondary: true
                    }
                }
            }
            TextArea {
                id: opinion
                width: parent.width
                enabled: !page.sending && !page.otherAccount
                label: appInfo.localized("rv_reviews") + " · " + text.length + "/1000"
                onTextChanged: {
                    if (text.length > 1000) {
                        var end = text.charCodeAt(999)
                        text = text.substring(0, end >= 0xd800 && end <= 0xdbff ? 999 : 1000)
                    }
                    page.remember()
                }
                placeholderText: appInfo.localized("rv_write")
            }
            TextField {
                id: nickname
                width: parent.width
                enabled: !page.sending && !page.otherAccount
                maximumLength: 50
                label: appInfo.localized("rv_name")
                placeholderText: label
                onTextChanged: page.remember()
            }
            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                spacing: Theme.paddingMedium
                ReviewLabel { text: appInfo.localized("rv_notice").replace("CC BY 4.0", page.license.replace(/-/g, " ")); secondary: true }
                ReviewLabel { text: mangrove.account; color: Theme.highlightColor }
                ReviewLabel {
                    id: mismatch
                    text: page.owner && mangrove.did && page.owner !== mangrove.did ? appInfo.localized("rv_other") : ""
                    color: Theme.errorColor
                }
                ReviewLabel { text: page.dirty && !page.saved && !autosave.running ? appInfo.localized("disk_error") : "" }
                ReviewStatus {}
                SailNavAction {
                    width: parent.width
                    enabled: page.score >= 1 && !!page.place && !mismatch.text && !mangrove.busy &&
                             !mangrove.waiting && mangrove.online && opinion.text.length <= 1000
                    text: appInfo.localized(mangrove.did ? "rv_publish" : "osm_account")
                    onClicked: {
                        if (!page.store()) return
                        if (!mangrove.did) {
                            pageStack.push(Qt.resolvedUrl("OsmAccountPage.qml"))
                            return
                        }
                        page.sending = true
                        mangrove.publish(page.subject)
                        if (!mangrove.busy && !mangrove.waiting) page.sending = false
                    }
                }
                Row {
                    width: parent.width
                    spacing: Theme.paddingSmall
                    SailNavAction {
                        width: (parent.width-parent.spacing)/2
                        primary: false
                        enabled: !page.sending && !page.otherAccount
                        text: appInfo.localized("save") + " · " + appInfo.localized("rv_drafts")
                        onClicked: if (page.store()) pageStack.pop()
                    }
                    SailNavAction {
                        width: (parent.width-parent.spacing)/2
                        primary: false
                        enabled: !page.sending
                        text: appInfo.localized("cancel")
                        onClicked: if (!page.dirty || page.store()) pageStack.pop()
                    }
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
