// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Page {
    id: page
    allowedOrientations: Orientation.All
    SilicaListView {
        id: list
        anchors.fill: parent
        model: mangrove.rows
        header: Column {
            width: list.width
            spacing: Theme.paddingMedium
            SailNavHeader { title: appInfo.localized("rv_reviews") }
            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                spacing: Theme.paddingMedium
                ReviewLabel { text: mangrove.title; font.pixelSize: Style.titleSize() }
                Flow {
                    width: parent.width
                    spacing: Theme.paddingMedium
                    Label {
                        visible: mangrove.stars > 0
                        text: mangrove.stars.toLocaleString(Qt.locale(), "f", 1)
                        color: Theme.highlightColor
                    }
                    StarRating { visible: stars > 0; stars: mangrove.stars; starSize: Theme.iconSizeSmall }
                    Label { text: "(" + list.count + ")"; color: Theme.secondaryColor }
                }
                ReviewLabel {
                    secondary: true
                    text: "Mangrove · " + appInfo.localized(mangrove.sourceKey) + (mangrove.updated ? " · " + Qt.formatDateTime(new Date(mangrove.updated * 1000), Qt.DefaultLocaleShortDate) : "")
                }
                SailNavAction {
                    visible: !!mangrove.subject
                    width: parent.width
                    text: mangrove.reviewed ? appInfo.localized("edit") + " · " + appInfo.localized("rv_reviews") : appInfo.localized("rv_write")
                    onClicked: pageStack.push(Qt.resolvedUrl("ReviewEditor.qml"), { subject: mangrove.subject })
                }
                SailNavAction {
                    visible: !!mangrove.subject
                    width: parent.width
                    primary: false
                    enabled: mangrove.automatic && mangrove.online && !mangrove.loading && !mangrove.busy
                    text: appInfo.localized(mangrove.automatic ? "rv_refresh" : "rv_offline")
                    onClicked: mangrove.refresh()
                }
                ReviewStatus {}
                ReviewLabel { text: !list.count && !mangrove.loading ? appInfo.localized("rv_empty") : ""; secondary: true }
            }
        }
        delegate: Item {
            width: list.width
            height: entry.height
            ReviewRow {
                id: entry
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                record: modelData
            }
        }
        VerticalScrollDecorator {}
    }
}
