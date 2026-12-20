// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import "SailNavStyle.js" as Style
import "notices.js" as Toast

Page {
    Rectangle { anchors.fill:parent; z:-1; color:Style.surface(Theme.colorScheme===Theme.LightOnDark) }
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    allowedOrientations: Orientation.All
    // Downloads move on the next start.
    backNavigation: !mapsStorage.movePending
    showNavigationIndicator: backNavigation
    onStatusChanged: if (status === PageStatus.Activating) mapsStorage.refresh()

    SilicaListView {
        id: listView
        anchors.fill: parent
        visible: !mapsStorage.movePending
        model: mapsStorage.locations

        header: Column {
            width: listView.width

            PageHeader {
                title: appInfo.localized("cmf_storage_title")
            }
            PageLabel {
                text: appInfo.localized("cmf_storage_summary")
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                bottomPadding: Theme.paddingLarge
            }
            PageLabel {
                visible: text.length > 0
                text: mapsStorage.currentFolder
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                bottomPadding: Theme.paddingMedium
            }
            DetailItem {
                label: appInfo.localized("maps_storage_downloaded")
                value: mapsStorage.downloadedSize
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: appInfo.localized("cmf_storage_choose_folder")
                onClicked: pageStack.push(folderPicker)
            }
            Item { width: 1; height: Theme.paddingMedium }
        }

        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeMedium
            highlighted: down || modelData.current
            onClicked: {
                if (modelData.current)
                    return
                var path = modelData.path
                remorseAction(appInfo.localized("cmf_storage_move"), function() {
                    if (!mapsStorage.moveTo(path))
                        Toast.showLong(appInfo.localized("cmf_storage_move_error"))
                })
            }

            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter

                Label {
                    width: parent.width
                    text: modelData.name
                    textFormat: Text.PlainText
                    highlighted: item.highlighted
                    truncationMode: TruncationMode.Fade
                }
                Label {
                    width: parent.width
                    text: modelData.details
                    textFormat: Text.PlainText
                    font.pixelSize: Theme.fontSizeSmall
                    color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                }
            }
        }

        VerticalScrollDecorator {}
    }

    Column {
        anchors.centerIn: parent
        width: parent.width - 2 * Theme.horizontalPageMargin
        visible: mapsStorage.movePending
        spacing: Theme.paddingLarge

        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: appInfo.localized("cmf_storage_restart")
            wrapMode: Text.Wrap
            color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
            font.pixelSize: Theme.fontSizeLarge
        }
        Button {
            anchors.horizontalCenter: parent.horizontalCenter
            text: appInfo.localized("close")
            onClicked: Qt.quit()
        }
    }

    Component {
        id: folderPicker
        FolderPickerPage {
            dialogTitle: appInfo.localized("cmf_storage_choose_folder")
            onSelectedPathChanged: if (selectedPath && !mapsStorage.moveToFolder(selectedPath))
                Toast.showLong(appInfo.localized("cmf_storage_move_error"))
        }
    }
}
