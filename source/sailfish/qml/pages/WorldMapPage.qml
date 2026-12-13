// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
import app.atlasfish 1.0

// The first start without the world overview maps, which the RPM doesn't bundle: the first screen of CoMaps
// Android, see WorldDownload. The map comes once they are there.
Page {
    Rectangle { anchors.fill:parent; z:-1; color:Style.surface(Theme.colorScheme===Theme.LightOnDark) }
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    id: page

    readonly property bool active: worldDownload.state === WorldDownload.Downloading
                                   || worldDownload.state === WorldDownload.Paused
    readonly property bool failed: worldDownload.state === WorldDownload.Failed

    allowedOrientations: Orientation.All
    backNavigation: false
    showNavigationIndicator: false

    Connections {
        target: worldDownload
        onStateChanged: if (worldDownload.state === WorldDownload.Ready) pageStack.pop()
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: Math.max(height, column.height)

        Column {
            id: column
            width: parent.width
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.paddingLarge

            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                width: Theme.iconSizeExtraLarge
                height: width
                fillMode: Image.PreserveAspectFit
                source: Qt.resolvedUrl("../../icons/branding/atlasfish.png")
            }
            PageLabel {
                text: page.failed ? worldDownload.errorTitle
                                  : appInfo.localized("download_resources", [worldDownload.totalSize])
                color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
                font.pixelSize: page.failed ? Theme.fontSizeLarge : Theme.fontSizeMedium
            }
            PageLabel {
                visible: page.failed
                text: worldDownload.errorMessage + "\nCheck your connection and available storage."
                color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
            }
            ProgressBar {
                width: parent.width
                visible: page.active
                value: worldDownload.progress
                valueText: Math.round(worldDownload.progress * 100) + "%"
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: {
                    switch (worldDownload.state) {
                    case WorldDownload.Downloading: return appInfo.localized("pause")
                    case WorldDownload.Paused: return appInfo.localized("continue_button")
                    case WorldDownload.Failed: return appInfo.localized("try_again")
                    default: return appInfo.localized("download")
                    }
                }
                onClicked: {
                    if (worldDownload.state === WorldDownload.Downloading)
                        worldDownload.pause()
                    else
                        worldDownload.start()
                }
            }
        }
    }
}
