// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
import Sailfish.Share 1.0
import "downloads.js" as Downloads
import "notices.js" as Toast
import "share.js" as Share

// The main menu, in the order of the Android one. Entries that act on the map return to it first.
Page {
    Rectangle { anchors.fill:parent; z:-1; color:Style.surface(Theme.colorScheme===Theme.LightOnDark) }
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    id: page

    property Item mapPage
    readonly property QtObject map: mapPage.mapItem

    allowedOrientations: Orientation.All



    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height

        Column {
            id: column
            width: parent.width

            PageHeader {
                title: appInfo.localized("menu")
            }
            MenuRow {
                icon: "image://theme/icon-m-add"
                text: appInfo.localized("placepage_add_place_button")
                onClicked: {
                    // An old map can't be edited: offered for update first.
                    var outdated = map.mapToUpdateForEditing()
                    if (outdated.countryId) {
                        pageStack.push(Qt.resolvedUrl("MessageDialog.qml"), {
                            title: appInfo.localized("contribute_to_osm_update_map"),
                            message: appInfo.localized("contribute_to_osm_update_map_description", [outdated.name]),
                            acceptText: appInfo.localized("download"),
                            acceptAction: function() {
                                Downloads.start(pageStack, function() { map.downloadMap(outdated.countryId) })
                            }
                        })
                        return
                    }
                    pageStack.pop(mapPage)
                    map.startChoosingPosition()
                }
            }
            MenuRow {
                icon: "image://theme/icon-m-cloud-download"
                text: appInfo.localized("download_maps")
                      + (downloads.updateCount > 0 ? " (" + downloads.updateCount + ")" : "")
                onClicked: {
                    // Leaves route planning.
                    if (map.routing.active)
                        map.routing.close()
                    pageStack.push(Qt.resolvedUrl("MapsPage.qml"))
                }
            }
            MenuRow {
                visible: appSettings.donateUrl !== ""
                icon: "../../icons/menu/ic_donate.svg"
                text: appInfo.localized("donate") + " · CoMaps"
                onClicked: Qt.openUrlExternally(appSettings.donateUrl)
            }
            MenuRow {
                icon: "image://theme/icon-m-setting"
                text: appInfo.localized("settings")
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"), { routing: map.routing })
            }
            MenuRow {
                icon: map.trackRecording ? "../../icons/menu/ic_track_recording_on.svg"
                                         : "../../icons/menu/ic_track_recording_off.svg"
                text: map.trackRecording ? appInfo.localized("stop_track_recording")
                                         : appInfo.localized("start_track_recording")
                // While recording it shows the recording.
                onClicked: {
                    pageStack.pop(mapPage)
                    if (map.trackRecording) {
                        mapPage.showRecording()
                    } else {
                        map.startTrackRecording()
                        Toast.show(appInfo.localized("track_recording"))
                    }
                }
            }
            MenuRow {
                icon: "../../icons/branding/atlasfish.png"
                monochrome: false
                text: appInfo.localized("help")
                onClicked: pageStack.push(Qt.resolvedUrl("HelpPage.qml"))
            }

        }

        VerticalScrollDecorator {}
    }
}
