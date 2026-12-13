// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

// acceptAction runs once the accepted dialog is gone, so that it can open another page.
Dialog {
    Rectangle { anchors.fill:parent; z:-1; color:Style.surface(Theme.colorScheme===Theme.LightOnDark) }
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    id: dialog

    property string title
    property string message
    property string acceptText
    property string cancelText
    property var acceptAction
    property bool _runAction

    allowedOrientations: Orientation.All
    onAccepted: _runAction = !!acceptAction
    onStatusChanged: {
        if (status === PageStatus.Inactive && _runAction) {
            _runAction = false
            runWhenPageStackIdle(acceptAction)
        }
    }

    // The dialog is already inactive while Silica ends its closing transition, and a push is refused until then
    // ("cannot push while transition is in progress"). So this waits on the page stack, which outlives the dialog.
    function runWhenPageStackIdle(action) {
        var stack = pageStack
        if (!stack.busy) {
            action()
            return
        }
        var runOnce = function() {
            if (stack.busy)
                return
            stack.busyChanged.disconnect(runOnce)
            action()
        }
        stack.busyChanged.connect(runOnce)
    }

    // Long messages, like the routing disclaimer, scroll in landscape.
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width

            DialogHeader {
                acceptText: dialog.acceptText !== "" ? dialog.acceptText : defaultAcceptText
                cancelText: dialog.cancelText !== "" ? dialog.cancelText : defaultCancelText
            }
            PageLabel {
                visible: text !== ""
                text: title
                font.pixelSize: Theme.fontSizeLarge
                color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
            }
            PageLabel {
                topPadding: Theme.paddingLarge
                text: message
                color: Theme.secondaryHighlightColor
            }
        }

        VerticalScrollDecorator {}
    }
}
