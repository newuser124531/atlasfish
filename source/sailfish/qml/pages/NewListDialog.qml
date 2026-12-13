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
    // MapPage holds links back while the user types here.
    property bool keepsUserInput: true
    // Called with the name, e.g. to move items to the new list.
    property var createAction

    allowedOrientations: Orientation.All
    canAccept: nameField.valid
    onAccepted: createAction(nameField.text)

    Column {
        width: parent.width

        DialogHeader {
            title: appInfo.localized("bookmarks_create_new_group")
            acceptText: appInfo.localized("create")
        }
        ListNameField {
            id: nameField
            focus: true
            EnterKey.enabled: canAccept
            EnterKey.iconSource: "image://theme/icon-m-enter-accept"
            EnterKey.onClicked: accept()
        }
    }
}
