// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Dialog {
    Rectangle { anchors.fill:parent; z:-1; color:Style.surface(Theme.colorScheme===Theme.LightOnDark) }
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    property QtObject placeEditor
    // Where to return to, past the editor.
    property Item returnPage

    allowedOrientations: Orientation.All
    canAccept: commentField.text.trim() !== ""
    acceptDestination: returnPage
    acceptDestinationAction: PageStackAction.Pop
    onAccepted: {
        placeEditor.placeDoesntExist(commentField.text)
        osmAccount.uploadChanges()
    }

    Column {
        width: parent.width

        DialogHeader {
            title: appInfo.localized("editor_place_doesnt_exist")
            acceptText: appInfo.localized("editor_report_problem_send_button")
        }
        TextArea {
            id: commentField
            width: parent.width
            focus: true
            label: text.trim() === "" ? appInfo.localized("delete_place_empty_comment_error")
                                      : appInfo.localized("editor_comment_hint")
            placeholderText: appInfo.localized("editor_comment_hint")
        }
    }
}
