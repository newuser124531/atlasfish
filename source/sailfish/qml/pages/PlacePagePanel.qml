// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
import Sailfish.Share 1.0
import app.atlasfish 1.0
import "bookmarks.js" as Bookmarks
import "clipboard.js" as ClipboardHelper
import "colors.js" as Colors
import "downloads.js" as Downloads
import "icons.js" as Icons
import "routepoints.js" as RoutePoints
import "notices.js" as Toast
import "share.js" as Share

// Not modal, so the map stays usable.
MapPanel {
    id: panel

    // MapItem.placePage; the uncreatable C++ type can't be a property type in Qt 5.6.
    property QtObject placePage
    // MapItem.routing and the MapItem.
    property QtObject routing
    property QtObject map
    property bool hoursExpanded
    property bool wikiExpanded
    // A line count for no limit: maximumLineCount can't be reset to unlimited on Qt 5.6.
    readonly property int unlimitedLines: 10000
    // A road warning on the route offers to avoid such roads, and a route point to be removed, instead.
    readonly property bool specialAction: placePage.roadToAvoid !== 0 || picking || placePage.isRoutePoint
    // A route slot waits for a place: this one fills it.
    readonly property bool picking: routing.pickType >= 0

    signal addPlaceClicked()
    // The close button or a swipe closed the panel, not a tap on the map or another selection.
    signal closedByUser()
    signal directionClicked()
    signal shareRequested()
    signal departuresRequested()

    function closeByUser() {
        placePage.close()
        closedByUser()
    }

    modal: false
    spacing: 0
    // A sideways swipe deselects the place, like the close button.
    swipeable: true
    onSwipedAway: closeByUser()
    shouldShow: placePage.open
    // Compact: only the header and the actions. A swipe up or a tap on the header brings the details back, and
    // a new place opens in full.
    compactable: true
    onCompactChanged: if (compact) flickable.contentY = 0
    Connections {
        target: panel.placePage
        onChanged: if (!panel.placePage.open) panel.compact = false
        onSelected: {
            panel.compact = false
            hoursExpanded = false
            wikiExpanded = false
            flickable.contentY = 0
        }

    }

    // Takes at most about the lower 60% of the map; beside the map in landscape, nearly the full height.
    SilicaFlickable {
        id: flickable
        width: parent.width
        height: compact ? headerItem.height
                        : Math.min(content.height, (panel.landscape ? panel.parent.height * 0.9 - topBarHeight
                                                                    : panel.parent.height * 0.6) - actions.height)
        contentHeight: content.height
        clip: true
        // Scrolling the compact header up is the swipe up.
        onContentYChanged: if (compact && contentY > Theme.paddingLarge) compact = false

        Column {
            id: content
            width: parent.width

            Item {
                id: headerItem
                width: parent.width
                height: Math.max(header.y + header.height, closeButton.y + closeButton.height,
                                 direction.visible ? direction.y + direction.height : 0) + Theme.paddingSmall

                // Under the buttons, which come later.
                MouseArea {
                    anchors.fill: parent
                    enabled: panel.compact
                    onClicked: panel.compact = false
                }

                Column {
                    id: header
                    y: Theme.paddingMedium
                    anchors {
                        left: parent.left
                        leftMargin: Theme.horizontalPageMargin
                        right: shareButton.left
                    }

                    Label {
                        width: parent.width
                        text: placePage.title
                        font.pixelSize: Style.bodySize()
                        font.weight: Font.Medium
                        color: Theme.primaryColor
                        wrapMode: Text.Wrap

                        MouseArea {
                            anchors.fill: parent
                            onPressAndHold: ClipboardHelper.copy(placePage.title)
                        }
                    }
                    Label {
                        width: parent.width
                        visible: text !== ""
                        text: placePage.secondaryTitle
                        font.pixelSize: Style.detailSize()
                        color: Theme.secondaryColor
                        wrapMode: Text.Wrap
                    }
                    // Tracks show their statistics instead.
                    Label {
                        width: parent.width
                        visible: text !== "" && !placePage.isTrack
                        text: placePage.subtitle
                        font.pixelSize: Style.detailSize()
                        color: Theme.secondaryColor
                        wrapMode: Text.Wrap
                    }
                    Label {
                        width: parent.width
                        visible: text !== ""
                        text: placePage.address
                        font.pixelSize: Style.detailSize()
                        color: Style.muted(Theme.colorScheme===Theme.LightOnDark)
                        wrapMode: Text.Wrap

                        MouseArea {
                            anchors.fill: parent
                            onPressAndHold: ClipboardHelper.copy(placePage.address)
                        }
                    }
                    // The Mangrove rating, opening the reviews.
                    BackgroundItem {
                        width: ratingRow.width + Theme.paddingMedium
                        height: Math.max(Theme.itemSizeSmall, ratingRow.height + Theme.paddingSmall)
                        Accessible.name: appInfo.localized("rv_reviews") + " " + mangrove.rows.length
                        visible: mangrove.rows.length > 0
                        onClicked: pageStack.push(Qt.resolvedUrl("ReviewsPage.qml"))

                        Row {
                            id: ratingRow
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: Theme.paddingSmall

                            Label {
                                anchors.verticalCenter: parent.verticalCenter
                                visible: mangrove.stars > 0
                                text: mangrove.stars.toLocaleString(Qt.locale(), "f", 1)
                                font.pixelSize: Style.detailSize()
                                color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
                            }
                            StarRating {
                                anchors.verticalCenter: parent.verticalCenter
                                visible: mangrove.stars > 0
                                stars: mangrove.stars
                            }
                            Label {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "(" + mangrove.rows.length + ")"
                                font.pixelSize: Style.detailSize()
                                color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
                            }
                        }
                    }
                }
                MapButton {
                    id: shareButton
                    size: Theme.itemSizeSmall
                    flat: true
                    anchors {
                        right: closeButton.left
                        top: closeButton.top
                    }
                    source:Qt.resolvedUrl("cmf-icons/share.svg")
                    description:appInfo.localized("share")
                    // A track is shared as a file.
                    onClicked: {
                        if (!placePage.isTrack) {
                            panel.shareRequested()
                            return
                        }
                        var trackId = placePage.userMarkId
                        Bookmarks.pickExportFormat(pageStack, function(type) { bookmarksIO.exportTrack(trackId, type) })
                    }
                }
                IconButton {
                    id: closeButton
                    width: Theme.itemSizeSmall
                    height: width
                    anchors {
                        right: parent.right
                        rightMargin: Theme.paddingMedium
                        top: parent.top
                        topMargin: Theme.paddingMedium
                    }
                    icon.source: "image://theme/icon-m-cancel"
                    onClicked: panel.closeByUser()
                }
                Row {
                    id: direction
                    anchors {
                        right: parent.right
                        rightMargin: Theme.horizontalPageMargin
                        top: closeButton.bottom
                    }
                    spacing: Theme.paddingSmall
                    visible: placePage.distance !== ""

                    Image {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Theme.iconSizeSmall
                        height: width
                        sourceSize: Qt.size(width, height)
                        source: "../../icons/placepage/ic_direction_pagepreview.png"
                        rotation: placePage.azimuth
                        visible: placePage.azimuth >= 0
                    }
                    Label {
                        text: placePage.distance
                        font.pixelSize: Style.detailSize()
                        color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
                    }
                }
                MouseArea {
                    anchors {
                        fill: direction
                        margins: -Theme.paddingSmall
                    }
                    enabled: direction.visible
                    onClicked: panel.directionClicked()
                }
            }

            ListItem {
                id: categoryRow
                visible: placePage.listName !== ""
                contentHeight: Theme.itemSizeSmall
                onClicked: Bookmarks.pickList(pageStack, placePage.listId,
                                              function(id) { placePage.setList(id) })

                ColorDot {
                    id: colorDot
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.iconSizeSmallPlus
                    color: placePage.color || "transparent"

                    MouseArea {
                        anchors {
                            fill: parent
                            margins: -Theme.paddingMedium
                        }
                        onClicked: pageStack.push(Qt.resolvedUrl("ColorPickerPage.qml"), {
                            title: appInfo.localized("choose_color"),
                            current: placePage.color,
                            chosen: function(colorIndex) { placePage.setColor(colorIndex) }
                        })
                    }
                }
                Label {
                    anchors {
                        left: colorDot.right
                        leftMargin: Theme.paddingLarge
                        right: editButton.left
                        verticalCenter: parent.verticalCenter
                    }
                    text: placePage.listName
                    truncationMode: TruncationMode.Fade
                    highlighted: categoryRow.highlighted
                }
                IconButton {
                    id: editButton
                    anchors {
                        right: parent.right
                        rightMargin: Theme.horizontalPageMargin - Theme.paddingMedium
                        verticalCenter: parent.verticalCenter
                    }
                    icon.source: "image://theme/icon-m-edit"
                    onClicked: pageStack.push(Qt.resolvedUrl("EditBookmarkPage.qml"),
                                              { itemId: placePage.userMarkId, isTrack: placePage.isTrack })
                }
            }
            Repeater {
                model: [placePage.notes, placePage.osmDescription]

                PageLabel {
                    visible: modelData !== ""
                    text: modelData
                    // The OpenStreetMap description is plain text.
                    textFormat: index === 0 ? Text.StyledText : Text.PlainText
                    font.pixelSize: Style.detailSize()
                    color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
                    bottomPadding: Theme.paddingMedium
                    linkColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)
                    onLinkActivated: Bookmarks.openUserLink(link)
                }
            }
            ListItem {
                id: countryRow

                readonly property var country: placePage.country
                readonly property bool busy: Downloads.busy(country.status)

                visible: !!country.countryId
                contentHeight: Theme.itemSizeMedium
                onClicked: Downloads.toggle(pageStack, panel.map, country)

                Icon {
                    id: countryIcon
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !countryRow.busy
                    source: "image://theme/icon-m-cloud-download"
                    sourceSize: Qt.size(Theme.iconSizeMedium, Theme.iconSizeMedium)
                    highlighted: countryRow.highlighted
                }
                ProgressCircle {
                    anchors.fill: countryIcon
                    visible: countryRow.busy
                    value: countryRow.country.progress || 0
                    progressColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)
                    backgroundColor: Theme.rgba(Theme.highlightDimmerColor, 0.5)
                }
                Label {
                    anchors {
                        left: countryIcon.right
                        leftMargin: Theme.paddingLarge
                        right: parent.right
                        rightMargin: Theme.horizontalPageMargin
                        verticalCenter: parent.verticalCenter
                    }
                    text: {
                        var name = countryRow.country.name || ""
                        if (countryRow.busy)
                            return appInfo.localized("cancel_download") + " • " + name
                        var action = countryRow.country.outdated ? "downloader_update_map" : "downloader_download_map"
                        return appInfo.localized(action) + " • " + name + " (" + (countryRow.country.size || "") + ")"
                    }
                    truncationMode: TruncationMode.Fade
                    highlighted: countryRow.highlighted
                }
            }

            ElevationProfile {
                visible: placePage.isTrack
                placePage: panel.placePage
            }

            // The sockets of a charging station, as tiles like on CoMaps Android.
            Flow {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: placePage.chargeSockets.length > 0
                spacing: Theme.paddingLarge
                bottomPadding: Theme.paddingMedium

                Repeater {
                    model: placePage.chargeSockets

                    Column {
                        width: Theme.itemSizeHuge

                        Icon {
                            anchors.horizontalCenter: parent.horizontalCenter
                            source: "../../icons/" + modelData.icon
                            sourceSize: Qt.size(Theme.iconSizeLarge, Theme.iconSizeLarge)
                        }
                        Label {
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData.type
                            font.pixelSize: Style.detailSize()
                            color: Style.muted(Theme.colorScheme===Theme.LightOnDark)
                            wrapMode: Text.Wrap
                        }
                        Label {
                            width: parent.width
                            visible: text !== ""
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData.power
                            font.pixelSize: Style.detailSize()
                        }
                        Label {
                            width: parent.width
                            visible: text !== ""
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData.count
                            font.pixelSize: Style.detailSize()
                        }
                    }
                }
            }

            BackgroundItem {
                width: parent.width
                height: hoursColumn.height + 2 * Theme.paddingMedium
                visible: placePage.openingHours !== ""
                onClicked: hoursExpanded = !hoursExpanded

                Icon {
                    id: hoursIcon
                    x: Theme.horizontalPageMargin
                    y: Theme.paddingMedium
                    source: "image://theme/icon-m-clock"
                }
                Column {
                    id: hoursColumn
                    y: Theme.paddingMedium
                    anchors {
                        left: hoursIcon.right
                        leftMargin: Theme.paddingLarge
                        right: expandIcon.left
                    }

                    Label {
                        width: parent.width
                        text: placePage.openTitle !== "" ? placePage.openTitle : placePage.openingHours
                        color: placePage.openState === PlacePage.Open ? Colors.open
                             : placePage.openState === PlacePage.Closed ? Colors.closed : Style.ink(Theme.colorScheme===Theme.LightOnDark)
                        wrapMode: Text.Wrap
                    }
                    Label {
                        width: parent.width
                        visible: text !== ""
                        text: placePage.openDescription
                        font.pixelSize: Style.detailSize()
                        color: Style.muted(Theme.colorScheme===Theme.LightOnDark)
                    }
                    Column {
                        width: parent.width
                        visible: hoursExpanded && placePage.openingSchedule.length > 0
                        topPadding: Theme.paddingSmall

                        Repeater {
                            model: placePage.openingSchedule

                            Row {
                                width: parent.width

                                Label {
                                    width: parent.width * 0.4
                                    text: modelData.days
                                    font.pixelSize: Style.detailSize()
                                    font.bold: modelData.today
                                    truncationMode: TruncationMode.Fade
                                }
                                Label {
                                    width: parent.width * 0.6
                                    text: modelData.hours
                                    font.pixelSize: Style.detailSize()
                                    font.bold: modelData.today
                                    wrapMode: Text.Wrap
                                }
                            }
                        }
                    }
                    // Rules that don't fit a weekly table.
                    Label {
                        width: parent.width
                        visible: hoursExpanded && placePage.openTitle !== "" && placePage.openingSchedule.length === 0
                        text: placePage.openingHours.split(";").map(function(rule) { return rule.trim() }).join("\n")
                        font.pixelSize: Style.detailSize()
                        wrapMode: Text.Wrap
                    }
                    Label {
                        width: parent.width
                        visible: hoursExpanded && text !== ""
                        topPadding: Theme.paddingSmall
                        text: placePage.openingHoursChecked
                        font.pixelSize: Style.detailSize()
                        color: Style.muted(Theme.colorScheme===Theme.LightOnDark)
                    }
                }
                Icon {
                    id: expandIcon
                    anchors {
                        right: parent.right
                        rightMargin: Theme.horizontalPageMargin
                    }
                    y: Theme.paddingMedium
                    visible: placePage.openTitle !== "" || placePage.openingSchedule.length > 0
                    source: hoursExpanded ? "image://theme/icon-m-up" : "image://theme/icon-m-down"
                }
            }

            Column {
                width: parent.width
                visible: placePage.wikiDescription !== "" || placePage.wikiUrl !== ""

                MenuRow {
                    icon: "../../icons/placepage/ic_wiki.svg"
                    text: appInfo.localized("read_in_wikipedia")
                    enabled: placePage.wikiUrl !== ""
                    onClicked: Qt.openUrlExternally(placePage.wikiUrl)
                }
                PageLabel {
                    id: wikiLabel
                    visible: placePage.wikiDescription !== ""
                    text: placePage.wikiDescription
                    textFormat: Text.StyledText
                    font.pixelSize: Style.detailSize()
                    maximumLineCount: wikiExpanded ? unlimitedLines : 9
                    elide: Text.ElideRight
                }
                Label {
                    x: Theme.horizontalPageMargin
                    visible: wikiLabel.truncated || wikiExpanded
                    text: wikiExpanded ? appInfo.localized("less") : appInfo.localized("text_more_button")
                    color: Style.accent(Theme.colorScheme===Theme.LightOnDark)
                    font.pixelSize: Style.detailSize()
                    bottomPadding: Theme.paddingMedium

                    MouseArea {
                        anchors.fill: parent
                        onClicked: wikiExpanded = !wikiExpanded
                    }
                }
            }

            Repeater {
                model: placePage.details

                MenuRow {
                    readonly property var categoryMatch: /^categories\/ic_(category_[a-z0-9_]+)\.svg$/.exec(modelData.icon)
                    icon: categoryMatch ? Icons.category(categoryMatch[1], Theme.colorScheme === Theme.LightOnDark)
                          : modelData.icon.indexOf("image://") === 0 ? modelData.icon : "../../icons/" + modelData.icon
                    monochrome: !categoryMatch
                    text: modelData.text
                    onClicked: {
                        if (modelData.url !== "")
                            Qt.openUrlExternally(modelData.url)
                        else
                            openMenu()
                    }

                    menu: ContextMenu {
                        MenuItem {
                            text: appInfo.localized("copy_value", [modelData.text])
                            onClicked: Clipboard.text = modelData.text
                        }
                        MenuItem {
                            visible: modelData.url !== "" && modelData.url !== modelData.text
                            text: appInfo.localized("copy_value", [modelData.url])
                            onClicked: Clipboard.text = modelData.url
                        }
                    }
                }
            }
            // Tracks have no single point to show or open elsewhere.
            MenuRow {
                visible: !placePage.isTrack
                icon: "image://theme/icon-m-whereami"
                text: placePage.coordinates
                onClicked: placePage.nextCoordinatesFormat()

                menu: ContextMenu {
                    Repeater {
                        model: placePage.coordinateValues

                        MenuItem {
                            text: appInfo.localized("copy_value", [modelData])
                            onClicked: Clipboard.text = modelData
                        }
                    }
                }
            }
            MenuRow {
                visible: !!mangrove.subject
                icon: "image://theme/icon-m-favorite"
                text: mangrove.reviewed ? appInfo.localized("edit") + " · " + appInfo.localized("rv_reviews") : appInfo.localized("rv_write")
                onClicked: pageStack.push(Qt.resolvedUrl("ReviewEditor.qml"), { subject: mangrove.subject })
            }
            MenuRow {
                visible: !!mangrove.subject && !mangrove.rows.length
                compact: true
                icon: "image://theme/icon-m-events"
                text: appInfo.localized("rv_reviews")
                onClicked: pageStack.push(Qt.resolvedUrl("ReviewsPage.qml"))
            }
            MenuRow {
                visible: placePage.canEdit && !routing.active
                enabled: placePage.editable
                icon: "image://theme/icon-m-edit"
                text: appInfo.localized("edit_place")
                onClicked: pageStack.push(Qt.resolvedUrl("EditPlacePage.qml"))
            }
            MenuRow {
                visible: placePage.canAddPlace && !routing.active
                enabled: placePage.editable
                icon: "image://theme/icon-m-add"
                text: appInfo.localized("placepage_add_place_button")
                onClicked: panel.addPlaceClicked()
            }
            MenuRow {
                visible: !placePage.isTrack && !panel.picking
                icon: "image://theme/icon-m-clock"
                text: appInfo.localized("cmf_ui_57")
                onClicked: panel.departuresRequested()
            }
            PageLabel {
                visible: text !== ""
                text: placePage.lastChecked
                font.pixelSize: Style.detailSize()
                color: Style.muted(Theme.colorScheme===Theme.LightOnDark)
                topPadding: Theme.paddingMedium
                bottomPadding: Theme.paddingLarge
            }
        }

        VerticalScrollDecorator {}
    }

    PlaceAction {
        width: parent.width
        visible: panel.picking && placePage.roadToAvoid === 0
        icon: routing.pickType === Routing.Start ? "../../icons/outline/route-from.svg"
            : routing.pickType === Routing.Finish ? "../../icons/outline/route-to.svg"
            : "../../icons/outline/route-via.svg"
        text: RoutePoints.pickActionTitle(routing.pickType, routing.pickIndex >= 0)
        onClicked: routing.pickPlace()
    }
    PlaceAction {
        width: parent.width
        visible: panel.specialAction && !(panel.picking && placePage.roadToAvoid === 0)
        icon: placePage.roadToAvoid === Routing.Toll ? "../../icons/outline/avoid-tolls.svg"
            : placePage.roadToAvoid === Routing.Dirty ? "../../icons/outline/avoid-unpaved.svg"
            : placePage.roadToAvoid === Routing.Ferry ? "../../icons/outline/avoid-ferry.svg"
            : "image://theme/icon-m-delete"
        text: placePage.roadToAvoid === Routing.Toll ? appInfo.localized("avoid_tolls")
            : placePage.roadToAvoid === Routing.Dirty ? appInfo.localized("avoid_unpaved")
            : placePage.roadToAvoid === Routing.Ferry ? appInfo.localized("avoid_ferry")
            : appInfo.localized("placepage_remove_stop")
        onClicked: {
            if (placePage.roadToAvoid !== 0)
                routing.avoidRoad(placePage.roadToAvoid)
            else
                routing.removePlacePoint()
        }
    }
    Row {
        id: actions

        readonly property bool canDeleteTrack: placePage.isTrack && !routing.active
        readonly property int count: (routing.active ? 4 : 3) + (placePage.apiBackUrl !== "" ? 1 : 0)
                                     + (canDeleteTrack ? 1 : 0)

        width: parent.width
        visible: !panel.specialAction

        PlaceAction {
            visible: placePage.apiBackUrl !== ""
            width: actions.width / actions.count
            icon: "image://theme/icon-m-back"
            text: appInfo.localized("back")
            onClicked: Qt.openUrlExternally(placePage.apiBackUrl)
        }
        PlaceAction {
            width: actions.width / actions.count
            icon: "../../icons/outline/route-from.svg"
            text: appInfo.localized("p2p_from_here")
            onClicked: routing.routeFromPlace()
        }
        PlaceAction {
            visible: routing.active
            width: actions.width / actions.count
            icon: "../../icons/outline/route-via.svg"
            text: appInfo.localized("placepage_add_stop")
            onClicked: routing.addStopFromPlace()
        }
        Loader {
            active: !routing.active
            visible: active
            width: actions.width / actions.count
            sourceComponent: saveAction
        }
        PlaceAction {
            visible: actions.canDeleteTrack
            width: actions.width / actions.count
            icon: "image://theme/icon-m-delete"
            text: appInfo.localized("delete")
            onClicked: {
                var trackId = placePage.userMarkId
                Remorse.popupAction(panel, appInfo.localized("delete"), function() {
                    bookmarksIO.deleteItems([{ id: trackId, isTrack: true }])
                })
            }
        }
        PlaceAction {
            width: actions.width / actions.count
            icon: "../../icons/outline/route-to.svg"
            text: appInfo.localized("p2p_to_here")
            onClicked: routing.routeToPlace()
        }
        Loader {
            active: routing.active
            visible: active
            width: actions.width / actions.count
            sourceComponent: saveAction
        }
    }
    Component {
        id: saveAction

        PlaceAction {
            icon: placePage.isBookmark ? "image://theme/icon-m-favorite-selected" : "image://theme/icon-m-favorite"
            text: placePage.isBookmark ? appInfo.localized("delete")
                : appInfo.localized(placePage.canRestoreBookmark ? "restore" : "save")
            onClicked: placePage.toggleBookmark()
        }
    }


}
