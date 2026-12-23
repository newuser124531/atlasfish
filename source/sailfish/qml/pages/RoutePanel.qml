// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as SailNavStyle
import app.atlasfish 1.0
import "downloads.js" as Downloads
import "notices.js" as Toast
import "routepoints.js" as RoutePoints

// Not modal, so places can still be picked on the map. Docked in the left half in landscape, like
// layout-land/routing_bottom_sheet.xml on Android.
MapPanel {
    id: panel

    // MapItem.routing; the uncreatable C++ type can't be a property type in Qt 5.6.
    property QtObject routing
    property QtObject placePage
    property bool suppressed: false
    property bool sharedHeader: false
    property bool sheetExpanded: false
    signal fitRequested()
    property real maximumHeight: parent.height*0.65
    property real collapsedHeight: parent.height*0.39
    function resizeSheet(value) { sheetExpanded=value; if(!value) routeBody.contentY=0; fitRequested() }
    onShouldShowChanged: {open=shouldShow;if(!shouldShow) { sheetExpanded=false; routeBody.contentY=0 }}
    showHandle:false
    property var routeChoices: routing.alternatives.length ? routing.alternatives : routing.built ? [{headline:routing.summary,arrival:routing.arrival,steps:routing.transitSteps,walkingDistance:routing.walkingDistance,ascentDescent:routing.ascentDescent}] : []
    readonly property var shownRouteIndices: {
        var result=[]
        if (!routeChoices.length) return result
        var selected=Math.max(0,Math.min(routing.selectedAlternative,routeChoices.length-1))
        if (!sheetExpanded) return [selected]
        for (var i=0;i<routeChoices.length;i++) result.push(i)
        return result
    }
    readonly property bool editPoints: sheetExpanded || !sharedHeader || routing.pickType>=0
    shouldShow: !suppressed && routing.active && !routing.navigating && !placePage.open
    readonly property bool hasStart: routing.points.length > 0 && routing.points[0].type === Routing.Start
    readonly property bool hasFinish: routing.points.length > 0
                                      && routing.points[routing.points.length - 1].type === Routing.Finish
    // The map space the sheet covers from the bottom; none beside it in landscape.

    // Empty slots and stops are picked like any place: from search, bookmarks or the map.
    signal searchClicked()
    signal bookmarksClicked()
    signal chooseOnMapClicked()
    signal retryLocation()
    property bool locationUnavailable: false
    signal onlinePlannerClicked(var endpoints)
    signal shareRequested()
    signal overviewRequested()

    readonly property bool onlineTransit: routing.modeSelected && routing.routerType === Routing.Transit
    readonly property bool driving: routing.modeSelected && routing.routerType === Routing.Vehicle
    readonly property bool canCompare: hasStart && hasFinish && routing.points.length === 2

    function openOnlinePlanner() {
        var points = routing.transitEndpoints()
        if (points.length !== 2) {
            Toast.showLong("Choose two locations. If using My Position, wait for a location update.")
            return
        }
        panel.onlinePlannerClicked(points)
    }

    // Navigation starts from the position, which is asked about first, and the disclaimer is accepted once.
    function startNavigation() {
        if (!routing.startIsMyPosition) {
            pageStack.push(Qt.resolvedUrl("MessageDialog.qml"), {
                title: appInfo.localized("p2p_only_from_current"),
                message: appInfo.localized("p2p_reroute_from_current"),
                acceptAction: function() { panel.checkDisclaimerAndStart() }
            })
            return
        }
        checkDisclaimerAndStart()
    }
    function checkDisclaimerAndStart() {
        if (routing.disclaimerAccepted) {
            routing.start()
            return
        }
        var message = "Follow local laws, road signs, and actual conditions. Routes and times are estimates; check services, closures, and access restrictions. Stay alert and use the app only when safe."
        pageStack.push(Qt.resolvedUrl("MessageDialog.qml"), {
            title: appInfo.localized("dialog_routing_disclaimer_title"),
            message: message,
            acceptText: appInfo.localized("accept"),
            acceptAction: function() {
                routing.acceptDisclaimer()
                routing.start()
            }
        })
    }

    width: landscape ? Math.round(parent.width / 2) : parent.width
    modal: false
    spacing: 0
    // It can't be swiped away; the close button ends the route.
    onOpenChanged: if (!open && shouldShow) open = true
    Connections { target:routing; onStateChanged:if(!routing.building && routing.built && panel.shouldShow) panel.fitRequested() }

    Connections {
        target: routing
        onMessage: Toast.show(text)
    }

    SheetHandle { id: handle; width:parent.width; expanded:panel.sheetExpanded; onResizeRequested:panel.resizeSheet(expanded) }
    Row {
        x:Theme.horizontalPageMargin; width:parent.width-2*x; height:Theme.itemSizeSmall; spacing:Theme.paddingSmall
        Label { width:Math.max(0,parent.width-closeRoute.width-nativeOptions.width-(shareRoute.visible?shareRoute.width+parent.spacing:0)-2*parent.spacing); anchors.verticalCenter:parent.verticalCenter; text:!routing.modeSelected?appInfo.localized("cmf_choose_travel_mode"):routing.building?appInfo.localized("cmf_ui_21"):panel.onlineTransit?appInfo.localized("cmf_ui_23"):panel.routeChoices.length>1?appInfo.localized("cmf_ui_routes_count",[String(panel.routeChoices.length)]):appInfo.localized("cmf_ui_22"); font.pixelSize:SailNavStyle.detailSize(); font.weight:Font.DemiBold; color:SailNavStyle.ink(Theme.colorScheme===Theme.LightOnDark); truncationMode:TruncationMode.Fade }
        MapButton { id:nativeOptions; size:Theme.itemSizeSmall; flat:true; source:Qt.resolvedUrl("cmf-icons/options.svg"); description:appInfo.localized("cmf_ui_5"); onClicked:pageStack.push(Qt.resolvedUrl("RoutingOptionsPage.qml"),{routing:routing}) }
        MapButton { id:shareRoute; size:Theme.itemSizeSmall; flat:true; visible:panel.hasStart&&panel.hasFinish; enabled:routing.modeSelected; source:Qt.resolvedUrl("cmf-icons/share.svg"); description:appInfo.localized("cmf_ui_50"); onClicked:panel.shareRequested() }
        MapButton { id:closeRoute; size:Theme.itemSizeSmall; flat:true; source:Qt.resolvedUrl("cmf-icons/close.svg"); description:appInfo.localized("close"); onClicked:routing.close() }
    }
    SilicaFlickable {
        id:routeBody
        width:parent.width
        height:Math.max(0,Math.min(content.height,Math.min(panel.maximumHeight,(panel.sheetExpanded?panel.maximumHeight:Math.min(panel.maximumHeight*0.83,Math.max(panel.collapsedHeight,choiceColumn.height+handle.height+bottomBar.height+Theme.itemSizeSmall+2*Theme.paddingLarge)))+handle.travel)-bottomBar.height-handle.height-Theme.itemSizeSmall-2*Theme.paddingLarge))
        contentHeight:content.height; clip:true
        boundsBehavior:Flickable.DragOverBounds
        property real startY:0
        property real maxDelta:0
        onMovementStarted:{startY=contentY;maxDelta=0}
        onContentYChanged:if(dragging&&Math.abs(contentY-startY)>Math.abs(maxDelta))maxDelta=contentY-startY
        onMovementEnded:{if(!panel.sheetExpanded&&maxDelta>Theme.paddingMedium)panel.resizeSheet(true);else if(panel.sheetExpanded&&startY<=Theme.paddingSmall&&maxDelta< -Theme.paddingMedium)panel.resizeSheet(false)}
        Column {
            id:content; width:parent.width; spacing:Theme.paddingSmall
            RouteModeStrip {
                x:Theme.horizontalPageMargin; width:parent.width-2*x; visible:!panel.sharedHeader
                modes:[{mode:Routing.Vehicle,title:appInfo.localized("cmf_ui_1"),icon:"car"},{mode:Routing.Transit,title:appInfo.localized("cmf_ui_2"),icon:"train"},{mode:Routing.Pedestrian,title:appInfo.localized("cmf_ui_3"),icon:"walk"},{mode:Routing.Bicycle,title:appInfo.localized("cmf_ui_4"),icon:"bike"},{mode:Routing.Ruler,title:"Measure",icon:"ruler"}]
                selected:routing.modeSelected ? routing.routerType : -1; onPicked:routing.setRouterType(mode)
            }
            Column {
                id:choiceColumn; x:Theme.horizontalPageMargin; width:parent.width-2*x; spacing:Theme.paddingSmall
                Repeater {
                    model:panel.shownRouteIndices
                    RouteChoiceCard {
                        width:choiceColumn.width; property int candidateIndex:modelData
                        property var candidate:panel.routeChoices[candidateIndex]||({})
                        selected:routing.alternatives.length?routing.selectedAlternative===candidateIndex:true
                        headline:candidate.headline||""; timing:candidate.arrival||""
                        subtitle:(panel.onlineTransit?appInfo.localized("cmf_ui_24"):candidate.distance||"")+(candidate.walkingDistance?" · "+candidate.walkingDistance:"")+(candidate.ascentDescent?" · "+candidate.ascentDescent:"")
                        badges:(candidate.steps||[]).map(function(s){return {text:s.number||s.distance||"",color:s.color||"",icon:s.icon&&s.icon.indexOf("walk")>=0?"walk":""}}).filter(function(s){return !!s.text||!!s.icon})
                        onChosen:if(!routing.building && routing.alternatives.length)routing.selectAlternative(candidateIndex)
                    }
                }
            }
            BusyIndicator { anchors.horizontalCenter:parent.horizontalCenter; running:routing.building; visible:running; size:BusyIndicatorSize.Small }
            SailNavAction {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: routing.drivingSteps.length > 0
                primary: false
                compact: true
                text: appInfo.localized("cmf_driving_overview")
                onClicked: panel.overviewRequested()
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: routing.waitingForPosition || routing.waitingToStart
                text: appInfo.localized(panel.locationUnavailable ? "current_location_unknown_error_title" : "cmf_ui_83")
                color: SailNavStyle.muted(Theme.colorScheme === Theme.LightOnDark)
                wrapMode: Text.Wrap
                font.pixelSize: SailNavStyle.detailSize()
            }
            Row {
                visible: routing.waitingForPosition || routing.waitingToStart
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                spacing: Theme.paddingSmall
                SailNavAction {
                    width: (parent.width - parent.spacing) / 2
                    compact: true
                    text: appInfo.localized("try_again")
                    onClicked: panel.retryLocation()
                }
                SailNavAction {
                    width: (parent.width - parent.spacing) / 2
                    compact: true
                    text: appInfo.localized("choose_on_map")
                    onClicked: {
                        routing.cancelPendingStart()
                        routing.startPick(routing.waitingForPosition && !routing.startIsMyPosition ? Routing.Finish : Routing.Start, -1)
                        panel.chooseOnMapClicked()
                    }
                }
            }
            Label { x:Theme.horizontalPageMargin;width:parent.width-2*x;visible:text!=="";text:routing.errorTitle;color:Theme.errorColor;wrapMode:Text.Wrap }
            Label { x:Theme.horizontalPageMargin;width:parent.width-2*x;visible:text!=="";text:routing.errorMessage;color:SailNavStyle.muted(Theme.colorScheme===Theme.LightOnDark);wrapMode:Text.Wrap;font.pixelSize:SailNavStyle.detailSize() }
            Row {
                x:Theme.horizontalPageMargin;width:parent.width-2*x;spacing:Theme.paddingSmall;visible:panel.sheetExpanded||routing.optionsError
                SailNavAction {
                    width: panel.driving ? parent.width : (parent.width - parent.spacing) / 2
                    primary: false
                    compact: true
                    text: appInfo.localized("cmf_swap_endpoints_label")
                    Accessible.name: appInfo.localized("cmf_swap_endpoints")
                    enabled: routing.canReverse
                    onClicked: routing.reverseRoute()
                }
                SailNavAction {visible:!panel.driving;width:(parent.width-parent.spacing)/2;primary:false;compact:true;text:appInfo.localized("cmf_ui_5");onClicked:pageStack.push(Qt.resolvedUrl("RoutingOptionsPage.qml"),{routing:routing})}
            }
            // Lower than on the track page, leaving room for the route points.
            ElevationChart {
                visible:panel.sheetExpanded && !!routing.elevation && Object.keys(routing.elevation).length>0
                height: Theme.itemSizeExtraLarge
                elevation: routing.elevation
                activePoint: routing.elevationActivePoint
                onPointClicked: routing.setElevationActivePoint(distance)
            }

            // Avoided roads are the likely cause of a failed car route.
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: routing.optionsError
                text: appInfo.localized("settings")
                onClicked: pageStack.push(Qt.resolvedUrl("RoutingOptionsPage.qml"), { routing: routing })
            }

            ProgressBar {
                width: parent.width
                visible: routing.downloadingMissingMaps
                indeterminate: routing.missingMapsProgress === 0
                value: routing.missingMapsProgress
                label: appInfo.localized("downloading")
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: routing.missingMaps.length > 0
                text: routing.downloadingMissingMaps ? appInfo.localized("cancel")
                    : appInfo.localized("download") + " (" + routing.missingMapsSize + ")"
                onClicked: {
                    if (routing.downloadingMissingMaps)
                        routing.cancelMissingMaps()
                    else
                        Downloads.start(pageStack, function() { routing.downloadMissingMaps() })
                }
            }

            // Press and hold a point to reorder or remove it.
            Item {
                width: parent.width
                visible:panel.editPoints
                height: visible ? card.height + Theme.paddingMedium : 0

                Item {
                    id: card
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    height: pointsColumn.height

                    Column {
                        id: pointsColumn
                        width: parent.width

                        RoutePointSlot {
                            visible: !panel.hasStart
                            empty: true
                            icon: "../../icons/routing/route_point_start.png"
                            preserveIconColors: true
                            text: appInfo.localized("cmf_from_placeholder")
                            onClicked: {routing.startPick(Routing.Start, -1);panel.searchClicked()}
                        }

                        Repeater {
                            model: routing.points

                            RoutePointSlot {
                                id: pointSlot
                                icon: modelData.isMyPosition ? "../../icons/routing/ic_location_arrow_blue.svg"
                                    : modelData.type === Routing.Start ? "../../icons/routing/route_point_start.png"
                                    : modelData.type === Routing.Finish ? "../../icons/routing/route_finish.png"
                                    : "../../icons/outline/stop-" + Math.max(1, Math.min(index, 9)) + ".svg"
                                preserveIconColors: !!modelData.isMyPosition || modelData.type === Routing.Start ||
                                                    modelData.type === Routing.Finish
                                text: modelData.title

                                menu: ContextMenu {
                                    MenuItem {
                                        visible: index > 0
                                        text: appInfo.localized("move_up")
                                        onClicked: routing.movePoint(index, index - 1)
                                    }
                                    MenuItem {
                                        visible: index < routing.points.length - 1
                                        text: appInfo.localized("move_down")
                                        onClicked: routing.movePoint(index, index + 1)
                                    }
                                    MenuItem {
                                        visible: modelData.type === Routing.Start && !modelData.isMyPosition
                                        text: appInfo.localized("core_my_position")
                                        onClicked: routing.setStartToMyPosition()
                                    }
                                    MenuItem {
                                        text: RoutePoints.pickTitle(modelData.type, true)
                                        onClicked: routing.startPick(modelData.type, index)
                                    }
                                    MenuItem {
                                        text: appInfo.localized("delete")
                                        onClicked: {
                                            var removed = index
                                            pointSlot.remorseDelete(function() { routing.removePoint(removed) })
                                        }
                                    }
                                }
                            }
                        }

                        RoutePointSlot {
                            visible: !panel.hasFinish
                            empty: true
                            icon: "../../icons/routing/route_finish.png"
                            preserveIconColors: true
                            text: appInfo.localized("cmf_to_placeholder")
                            onClicked: {routing.startPick(Routing.Finish, -1);panel.searchClicked()}
                        }
                        RoutePointSlot {
                            visible: panel.hasStart && panel.hasFinish && routing.canAddStop
                            icon: "image://theme/icon-m-add"
                            text: appInfo.localized("placepage_add_stop")
                            accent: true
                            onClicked: routing.startPick(Routing.Intermediate, -1)
                        }
                    }
                }
            }

            Column {
                width: parent.width
                visible: routing.pickType >= 0

                SectionHeader {
                    text: RoutePoints.pickTitle(routing.pickType, routing.pickIndex >= 0)
                }
                Flow {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    spacing: Theme.paddingMedium

                    Button {
                        text: appInfo.localized("search")
                        onClicked: panel.searchClicked()
                    }
                    Button {
                        text: appInfo.localized("bookmarks")
                        onClicked: panel.bookmarksClicked()
                    }
                    Button {
                        text: appInfo.localized("choose_on_map")
                        onClicked: panel.chooseOnMapClicked()
                    }
                    Button {
                        visible: routing.pickType !== Routing.Intermediate
                        text: appInfo.localized("p2p_your_location")
                        onClicked: routing.pickMyPosition()
                    }
                    Button {
                        text: appInfo.localized("cancel")
                        onClicked: routing.cancelPick()
                    }
                }
                Item {
                    width: 1
                    height: Theme.paddingMedium
                }
            }
        }

        VerticalScrollDecorator {}
    }

    // Search, bookmarks and save before the start button, as on Android.
    Row {
        id: bottomBar

        x: Theme.paddingMedium
        width: parent.width - x - Theme.horizontalPageMargin
        height: Theme.itemSizeMedium

        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            icon.source: "image://theme/icon-m-search"
            Accessible.name: appInfo.localized("search")
            onClicked: panel.searchClicked()
        }
        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            icon.source: "image://theme/icon-m-favorite"
            Accessible.name: appInfo.localized("bookmarks")
            onClicked: panel.bookmarksClicked()
        }
        // Saves the route as a track, once per built route.
        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            icon.source: "image://theme/icon-m-downloads"
            Accessible.name: appInfo.localized("save")
            enabled: routing.built && !routing.routeSaved
            onClicked: routing.saveRoute()
        }
        Item {
            width: Theme.paddingMedium
            height: 1
        }
        SailNavAction {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(0, bottomBar.width - x)
            enabled: panel.onlineTransit ? panel.canCompare : routing.canStart || routing.waitingToStart
            text: panel.onlineTransit ? appInfo.localized("cmf_ui_20")
                : appInfo.localized(routing.waitingToStart ? "cancel" : "cmf_ui_18")
            onClicked: {
                if (panel.onlineTransit)
                    panel.openOnlinePlanner()
                else if (routing.waitingToStart)
                    routing.cancelPendingStart()
                else
                    panel.startNavigation()
            }
        }
    }
}
