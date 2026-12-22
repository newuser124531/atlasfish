import QtQuick 2.6
import Sailfish.Silica 1.0

// Both views operate on the same search model. Keep the view switch first.
Flickable {
    id: bar
    property var sourceModel
    property bool mapMode: false
    property bool canShowMap: false
    signal switchView()

    readonly property double epoch: sourceModel ? sourceModel.hoursEpoch : -1
    readonly property real naturalWidth: mode.implicitWidth + hours.implicitWidth + rating.implicitWidth + 2 * buttons.spacing
    // Share spare space on phones, but avoid stretching the controls across a landscape map.
    readonly property real extra: Math.max(0, Math.min(Theme.paddingLarge, Math.floor((width - naturalWidth) / 3)))

    height: mode.implicitHeight
    contentHeight: height
    contentWidth: Math.max(width, buttons.width)
    flickableDirection: Flickable.HorizontalFlick
    interactive: contentWidth > width
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    onVisibleChanged: if (sourceModel && !sourceModel.query) contentX = 0
    onContentWidthChanged: if (contentX > contentWidth - width) contentX = Math.max(0, contentWidth - width)
    onWidthChanged: if (contentX > contentWidth - width) contentX = Math.max(0, contentWidth - width)

    Row {
        id: buttons
        x: Math.max(0, Math.floor((bar.width - width) / 2))
        spacing: Theme.paddingSmall

        SailNavPill {
            id: mode
            width: implicitWidth + bar.extra
            enabled: bar.mapMode || bar.canShowMap
            // Silica names its bulleted list glyph “events”. The icon shows the destination view.
            iconSource: bar.mapMode ? "image://theme/icon-m-events" : "image://theme/icon-m-location"
            text: appInfo.localized(bar.mapMode ? "list" : "cmf_ui_96")
            Accessible.name: bar.mapMode ? text : appInfo.localized("search_show_on_map")
            onClicked: bar.switchView()
        }

        SailNavPill {
            id: hours
            width: implicitWidth + bar.extra
            iconSource: "image://theme/icon-m-clock"
            selected: bar.epoch >= 0
            text: bar.epoch > 0 ? Qt.formatDateTime(new Date(bar.epoch), "ddd hh:mm")
                                : appInfo.localized(bar.epoch === 0 ? "cmf_ui_38" : "cmf_ui_39")
            Accessible.name: appInfo.localized("cmf_ui_40") + " · " + (selected ? text : appInfo.localized("cmf_ui_41"))
            onClicked: {
                var dialog = pageStack.push(Qt.resolvedUrl("OpeningFilterPage.qml"), { epoch: bar.epoch })
                dialog.accepted.connect(function() {
                    bar.sourceModel.hoursEpoch = dialog.selectedEpoch
                })
            }
        }

        RatingFilter {
            id: rating
            width: implicitWidth + bar.extra
            sourceModel: bar.sourceModel
        }
    }
}
