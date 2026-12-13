// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

// Items are {name, color, selected}; picked is called with the index, then the page goes back.
Page {
    Rectangle { anchors.fill:parent; z:-1; color:Style.surface(Theme.colorScheme===Theme.LightOnDark) }
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    id: page

    property string title
    property var items: []
    property var picked
    property string addText
    property var addAction

    allowedOrientations: Orientation.All

    SilicaListView {
        anchors.fill: parent
        header: PageHeader {
            title: page.title
        }
        model: page.items

        delegate: ListItem {
            highlighted: down || !!modelData.selected
            onClicked: {
                page.picked(index)
                pageStack.pop()
            }

            ColorDot {
                id: colorDot
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                visible: !!modelData.color
                width: visible ? Theme.iconSizeSmall : 0
                color: modelData.color || "transparent"
            }
            Label {
                anchors {
                    left: colorDot.right
                    leftMargin: colorDot.visible ? Theme.paddingLarge : Theme.horizontalPageMargin
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                text: modelData.name
                truncationMode: TruncationMode.Fade
                highlighted: parent.highlighted
            }
        }

        Component.onCompleted: {
            for (var i = 0; i < page.items.length; ++i) {
                if (page.items[i].selected) {
                    positionViewAtIndex(i, ListView.Center)
                    break
                }
            }
        }

        PullDownMenu {
            visible: !!page.addAction
            MenuItem {
                text: page.addText
                onClicked: page.addAction()
            }
        }

        VerticalScrollDecorator {}
    }
}
