// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import "notices.js" as Toast
import "SailNavStyle.js" as Style

Page {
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
                font.pixelSize: Style.detailSize()
                color: Theme.secondaryHighlightColor
                bottomPadding: Theme.paddingLarge
            }
            PageLabel {
                visible: text.length > 0
                text: mapsStorage.currentFolder
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.pixelSize: Style.detailSize()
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
            contentHeight: Math.max(Theme.itemSizeMedium, locationLabels.implicitHeight + 2 * Theme.paddingSmall)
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
                id: locationLabels
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x - (selected.visible ? selected.width + Theme.paddingSmall : 0)
                anchors.verticalCenter: parent.verticalCenter

                Label {
                    width: parent.width
                    text: modelData.name
                    textFormat: Text.PlainText
                    color: modelData.current || item.highlighted ? Theme.highlightColor : Theme.primaryColor
                    truncationMode: TruncationMode.Fade
                }
                Label {
                    width: parent.width
                    text: modelData.details
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    font.pixelSize: Style.detailSize()
                    color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                }
            }
            Icon {
                id: selected
                visible: modelData.current
                anchors.right: parent.right
                anchors.rightMargin: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                source: "image://theme/icon-s-accept"
                color: Theme.highlightColor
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
            color: Theme.highlightColor
            font.pixelSize: Style.titleSize()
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
