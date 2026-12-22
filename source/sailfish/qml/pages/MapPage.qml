// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as SailNavStyle
import "JourneyProgress.js" as Progress
import "JourneySummary.js" as ShareText
import Nemo.Notifications 1.0
import app.atlasfish 1.0
import "clipboard.js" as ClipboardHelper
import "downloads.js" as Downloads
import "icons.js" as Icons
import "notices.js" as Toast
import "notifications.js" as Notifications
import Sailfish.Share 1.0
import "share.js" as Share

Page {
    palette.primaryColor: SailNavStyle.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor: SailNavStyle.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor: SailNavStyle.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor: SailNavStyle.accent(Theme.colorScheme===Theme.LightOnDark)

    id: page

    // For children, where "map: map" would bind to their own property.
    readonly property QtObject mapItem: map
    readonly property bool navigating: map.routing.navigating
    readonly property bool guiding: navigating || transitPanel.guiding
    readonly property bool onlineTransit: transitPanel.visible
    readonly property bool choosingPosition: map.choosingPosition
    readonly property bool mapIsDark: {
        switch (appSettings.mapAppearance) {
        case AppSettings.AppearanceDark: return true
        case AppSettings.AppearanceScheduled: return map.routing.darkOutside
        case AppSettings.AppearanceAuto:
            if (Theme.colorScheme === Theme.LightOnDark)
                return true
            break
        }
        return appSettings.autoNightInNavigation && page.navigating && map.routing.darkOutside
    }
    readonly property real bottomPanelsSize: Math.max(placePagePanel.bottomInset, routePanel.bottomInset,
                                                      recordingPanel.bottomInset, transitPanel.visible ? transitPanel.height : 0)
    // The lowest of the controls along the top right edge, or the padded camera notch in portrait; the compass
    // goes below it.
    readonly property real topControlsBottom: Math.max(topInset + buttonMargin,
        recordingButton.visible ? recordingButton.y + recordingButton.height : 0,
        navigationTopPanel.visible ? navigationTopPanel.y + navigationTopPanel.rightHeight : 0,
        discoveryBar.visible ? discoveryBar.y + discoveryBar.height : 0,
        journeyContext.visible ? journeyContext.y + journeyContext.height : 0,
        mapLayersButton.visible ? mapLayersButton.y + mapLayersButton.height : 0,
        positionChooser.visible ? positionChooser.y + positionChooser.height : 0)
    // Silica keeps landscape pages clear of the camera notch.
    readonly property real notchDepth: {
        var cutout = Screen.topCutout
        return cutout ? Math.max(0, Number(cutout.height) || 0) : 0
    }
    readonly property real topInset: page.orientation === Orientation.Portrait ? notchDepth : 0
    // For the navigation and downloader layouts that keep the Android sizes.
    readonly property real androidDp: myPositionButton.androidDp
    readonly property real buttonMargin: Theme.paddingMedium
    // While the user types on a keepsUserInput page, the action waits for it to close rather than drop the input.
    property var pendingAction
    // A long tap on the empty map toggles the map buttons, except while a route is planned or followed.
    property bool fullscreen
    // The position chooser picks a route point or a position for another app instead of a new object's place.
    property bool choosingRoutePoint
    property var pendingEndpointCommit: null
    property int pendingEndpointType: -1
    property bool pendingEndpointMissingOnly: false
    property string choosingPersonalKey: ""
    property bool choosingApiPoint
    property string apiAppName
    property string apiBackUrl
    // Closing a search result's place page returns to the results; another selection or a map tap forgets it.
    property bool placeFromSearch
    property bool mapSearchSelection
    property string lastAutomaticTransit: ""
    property string transitPreferenceKey: ""
    property bool nativeTransitFallback: false
    function transitKey(points) {
        return points.length===2 ? [points[0].myPosition?"current":points[0].lat.toFixed(5)+","+points[0].lon.toFixed(5),points[1].lat.toFixed(5),points[1].lon.toFixed(5)].join(",") : ""
    }
    function autoTransit() {
        if (page.status!==PageStatus.Active || pageStack.busy || onlinePlanner.busy || onlineTransit || navigating || choosingPosition || map.placePage.open || map.routing.pickType>=0) return
        if (!map.routing.active || !map.routing.modeSelected || map.routing.routerType!==Routing.Transit || !routePanel.canCompare) {
            lastAutomaticTransit=""; if(transitPreferenceKey)onlinePlanner.resetPreferences(); transitPreferenceKey=""; nativeTransitFallback=false; return
        }
        var points=map.routing.transitEndpoints()
        var key=transitKey(points)
        if (!key || key===lastAutomaticTransit) return
        lastAutomaticTransit=key
        page.openOnlinePlanner(points)
    }
    Timer { interval:500; repeat:true; running:Qt.application.active && page.status===PageStatus.Active && !pageStack.busy && !page.onlineTransit && !page.navigating && !map.placePage.open && !page.choosingPosition && map.routing.pickType<0 && routePanel.canCompare && map.routing.active && map.routing.modeSelected && map.routing.routerType===Routing.Transit; onTriggered:page.autoTransit() }
    property bool pendingPlaceFit:false
    Timer { id:fitPlaceTimer; interval:350; onTriggered:if(page.status===PageStatus.Active && page.pendingPlaceFit && map.placePage.open && page.placeFromSearch){page.pendingPlaceFit=false;map.fitSelectedPlace()} }
    onStatusChanged:if(status===PageStatus.Active){if(pendingPlaceFit)fitPlaceTimer.restart();if(transitPanel.comparing&&transitPanel.needsFit)fitTransitTimer.restart()}


    function openSearchFromCover() {
        runOnMap(openSearch)
    }
    function runOnMap(action) {
        for (var p = pageStack.currentPage; p && p !== page; p = pageStack.previousPage(p)) {
            if (p.keepsUserInput) {
                pendingAction = action
                return
            }
        }
        pendingAction = null
        pageStack.pop(page, PageStackAction.Immediate)
        action()
    }
    function runPendingAction() {
        if (pendingAction && !pageStack.busy)
            runOnMap(pendingAction)
    }
    function openSearch() {
        var searchPage = pageStack.push(Qt.resolvedUrl("SearchPage.qml"), { search: search, map: map })
        searchPage.resultActivated.connect(function() { page.showSearchSelection(false) })
    }
    function showSearchSelection(fromMap) {
        forgetSearchResult.stop()
        placeFromSearch = true
        mapSearchSelection = fromMap
        map.markSearchSelection()
        pendingPlaceFit = true
        fitPlaceTimer.restart()
    }
    function clearSearchSelection() {
        placeFromSearch = false
        pendingPlaceFit = false
        map.clearSearchSelection()
    }
    function openVoiceSettings() {
        pageStack.push(Qt.resolvedUrl("SailNavVoicePage.qml"), { routing: map.routing })
    }
    function endpointLabel(type) {
        if(transitPanel.comparing && transitPanel.endpoints.length===2) {
            var p=transitPanel.endpoints[type===Routing.Start?0:1]
            return p.name||appInfo.localized("cmf_ui_37")
        }
        for(var i=0;i<map.routing.points.length;i++) if(map.routing.points[i].type===type) return map.routing.points[i].title
        return appInfo.localized(type===Routing.Start?"cmf_from_placeholder":"cmf_to_placeholder")
    }
    function chooseRouteEndpoint(type) {
        if(pageStack.busy){page.queueRouteEndpoint(type,false);return}
        var replacingOnline=transitPanel.comparing||transitPanel.guiding
        var index=-1
        for(var i=0;i<map.routing.points.length;i++)if(map.routing.points[i].type===type)index=i
        var originalPoints=replacingOnline?transitPanel.endpoints.slice():[]
        if(map.routing.pickType===type)index=map.routing.pickIndex
        search.hoursEpoch=-1;search.query=""
        var picker=pageStack.push(Qt.resolvedUrl("SearchPage.qml"),{search:search,map:map,pickingPersonal:true,pickingRoute:true,routeTitle:appInfo.localized(type===Routing.Start?"cmf_from_placeholder":"cmf_to_placeholder")})
        function prepare() {
            if(onlinePlanner.busy)onlinePlanner.cancel()
            if(replacingOnline) {
                transitPanel.stop();map.routing.planRoute(Routing.Transit,originalPoints)
                // Prevent an automatic search for the old pair while the replacement is being picked.
                page.lastAutomaticTransit=page.transitKey(originalPoints)
            }
            map.routing.startPick(type,index)
        }
        function commit(point) {
            if(!Progress.validPoint(point)||Math.abs(point.lat)>85){Toast.showLong(appInfo.localized("cmf_ui_83"));return false}
            prepare()
            if(!map.routing.pickNamedPoint(point)) {map.routing.cancelPick();Toast.showLong(appInfo.localized("cmf_ui_83"));return false}
            page.lastAutomaticTransit=""
            return true
        }
        picker.pointPicked.connect(function(point){commit(point)})
        picker.currentLocationPicked.connect(function(){
            var fix=map.transitPosition
            if(!Progress.freshFix(fix,Date.now(),100)||fix.simulated){map.requestSailNavLocation();Toast.showLong(appInfo.localized("cmf_ui_83"));return}
            if(commit({lat:fix.lat,lon:fix.lon,name:appInfo.localized("core_my_position"),myPosition:type===Routing.Start}))pageStack.pop()
        })
        picker.mapPickRequested.connect(function(){page.pendingEndpointCommit=commit;page.choosingRoutePoint=true;map.startChoosingPosition(false)})
    }
    function swapRouteEndpoints() {
        if(pageStack.busy || page.choosingPosition || map.routing.pickType>=0)return
        if(!transitPanel.comparing && !transitPanel.guiding) {
            if(!map.routing.canReverse)return
            page.pendingEndpointType=-1
            page.lastAutomaticTransit=""
            map.routing.reverseRoute()
            return
        }
        if(transitPanel.endpoints.length!==2)return
        var points=transitPanel.endpoints
        if(!Progress.validPoint(points[0]) || !Progress.validPoint(points[1]))return
        // The former origin becomes a fixed destination, including a My Position snapshot.
        var reversed=[{lat:points[1].lat,lon:points[1].lon,name:points[1].name||"",myPosition:!!points[1].myPosition},
                      {lat:points[0].lat,lon:points[0].lon,name:points[0].name||"",myPosition:false}]
        if(onlinePlanner.busy)onlinePlanner.cancel()
        transitPanel.stop()
        page.pendingEndpointType=-1
        page.lastAutomaticTransit=""
        search.query=""
        map.routing.planRoute(Routing.Transit,reversed)
        page.openOnlinePlanner(reversed,0,"",true,0)
    }
    function queueRouteEndpoint(type, missingOnly) {
        pendingEndpointType=type
        pendingEndpointMissingOnly=!!missingOnly
    }
    function showPendingEndpoint() {
        if(pendingEndpointType<0)return
        if(pageStack.busy||page.status!==PageStatus.Active||!Qt.application.active)return
        var type=pendingEndpointType,missingOnly=pendingEndpointMissingOnly
        pendingEndpointType=-1
        if(missingOnly) {
            if(!map.routing.active)return
            for(var i=0;i<map.routing.points.length;i++)if(map.routing.points[i].type===type)return
        }
        page.chooseRouteEndpoint(type)
    }
    function finishRouteMapPick() {
        var commit=pendingEndpointCommit
        var coordinates=map.confirmChosenPosition(false)
        if(coordinates.length!==2){Toast.showLong(appInfo.localized("cmf_ui_83"));return false}
        var point=map.describeSailNavPoint(coordinates[0],coordinates[1])
        if(!Progress.validPoint(point)||Math.abs(point.lat)>85){Toast.showLong(appInfo.localized("cmf_ui_83"));return false}
        if(commit)return commit(point)
        map.routing.pickPosition(coordinates[0],coordinates[1])
        return true
    }
    Timer { id:endpointPrompt;interval:120;running:page.pendingEndpointType>=0 && page.status===PageStatus.Active && Qt.application.active && !pageStack.busy;onTriggered:page.showPendingEndpoint() }
    function exploreCategory(key) {
        var categories = search.categories()
        for (var i = 0; i < categories.length; ++i) {
            if (categories[i].key === key) {
                search.searchCategory(categories[i].name, false)
                return
            }
        }
    }

    function openStationBoard(stop, line, direction) {
        pageStack.push(Qt.resolvedUrl("StationBoardPage.qml"), { mainPlanner: onlinePlanner, mapItem:map, stop: stop||({}), mapPoint:map.transitBoardPoint(), followLocation:!Progress.validPoint(stop), lineFilter: line || "", directionFilter: direction || "" })
    }
    function openNearbyDepartures() { openStationBoard(map.placePage.open?map.transitBoardPoint():({}),"","") }
    function openSavedJourney() {
        if (onlineTransit || navigating || onlinePlanner.busy) return
        var saved = onlinePlanner.loadJourney()
        if (!saved.journey || !saved.endpoints) { Toast.showLong("No usable saved journey."); return }
        map.placePage.close()
        if (map.routing.active) map.routing.close()
        search.query = ""
        transitPanel.openComparison([saved.journey], saved.endpoints)
    }
    function directionsToPersonal(place, mode) {
        pageStack.pop(page,PageStackAction.Immediate)
        map.placePage.close()
        search.query = ""
        if (!map.routing.routeToSavedPlace(mode,place)) { Toast.showLong("Choose a valid saved place."); return }
        if (mode === Routing.Transit) {
            var points = map.routing.transitEndpoints()
            if (points.length === 2) page.openOnlinePlanner(points)
        }
    }
    function choosePersonal(key) {
        if (onlineTransit || navigating) { Toast.showLong("Stop the current journey first."); return }
        pageStack.pop(page,PageStackAction.Immediate)
        choosingPersonalKey = key
        map.startChoosingPosition(false)
    }
    function openPersonalSearch(key) {
        if(onlineTransit||navigating){Toast.showLong("Stop the current journey first.");return}
        search.hoursEpoch=-1
        search.query=""
        var picker=pageStack.push(Qt.resolvedUrl("SearchPage.qml"),{search:search,map:map,pickingPersonal:true,personalTitle:appInfo.localized(key==="home"?"cmf_ui_32":"cmf_ui_33")})
        picker.pointPicked.connect(function(point){
            if(onlinePlanner.setPersonalPlace(key,point)){search.query="";Toast.showLong("Address saved")}
            else Toast.showLong("Could not save the address")
        })
    }
    function saveCurrentPersonal(key) {
        if(!Progress.freshFix(map.transitPosition,Date.now(),100)||map.transitPosition.simulated){map.requestSailNavLocation();Toast.showLong(appInfo.localized("cmf_ui_83"));return}
        var point=map.describeSailNavPoint(map.transitPosition.lat,map.transitPosition.lon)
        if(onlinePlanner.setPersonalPlace(key,point))Toast.showLong("Address saved")
        else Toast.showLong("Could not save the address")
    }
    function openPersonalPlaces() {
        var selected = map.placePage.open ? map.transitBoardPoint() : ({})
        var tools = pageStack.push(Qt.resolvedUrl("PersonalPlacesPage.qml"), { planner: onlinePlanner, mapPoint: selected })
        tools.directions.connect(page.directionsToPersonal)
        tools.chooseRequested.connect(page.choosePersonal)
        tools.addressRequested.connect(page.openPersonalSearch)
        tools.currentRequested.connect(function(key){page.saveCurrentPersonal(key);tools.refresh()})
    }
    function openRegional(index, name) {
        pageStack.push(Qt.resolvedUrl("RegionalBoardsPage.qml"), { mainPlanner: onlinePlanner, initialProvider: index, stationName: name || "" })
    }
    function openSailNavSettings() {
        pageStack.push(Qt.resolvedUrl("SailNavSettingsPage.qml"), { planner: onlinePlanner, routing: map.routing, mapPage: page })
    }
    function openDrivingOverview() {
        var overview = pageStack.push(Qt.resolvedUrl("DrivingOverviewPage.qml"), { routing: map.routing })
        overview.showOnMap.connect(function() { page.runOnMap(function() { map.fitNativeRoute() }) })
    }
    function showShare(payload, heading, point, points, mode) {
        if(!payload)return
        runOnMap(function(){
            sharePanel.payload=payload; sharePanel.title=heading; sharePanel.point=point||({}); sharePanel.points=points||[]; sharePanel.mode=mode||""; sharePanel.open=true
        })
    }
    function sharePoint(point) {
        if (!Progress.validPoint(point)) { Toast.showLong("Select a location first."); return }
        showShare(ShareText.location(point),appInfo.localized("cmf_ui_49"),point,[],"")
    }
    function shareCurrentRoute() {
        if (onlineTransit && transitPanel.journey) {
            showShare(ShareText.journey(transitPanel.journey,transitPanel.endpoints),appInfo.localized("cmf_ui_51"),transitPanel.endpoints[1],transitPanel.endpoints,"transit"); return
        }
        var points=map.routing.transitEndpoints()
        if(points.length!==2){ Toast.showLong("Choose a start and destination."); return }
        var mode=map.routing.routerType===Routing.Pedestrian?"walking":map.routing.routerType===Routing.Bicycle?"bicycling":map.routing.routerType===Routing.Transit?"transit":"driving"
        showShare("AtlasFish · "+mode+"\n"+ShareText.location(points[0])+"\n→\n"+ShareText.location(points[1]),appInfo.localized("cmf_ui_50"),points[1],points,mode)
    }
    function externalRouteUrl(points, mode) {
        if(points && points.length===2 && Progress.validPoint(points[0]) && Progress.validPoint(points[1])) {
            var a=points[0],b=points[1]
            return "https://www.google.com/maps/dir/?api=1&origin="+a.lat.toFixed(6)+","+a.lon.toFixed(6)+"&destination="+b.lat.toFixed(6)+","+b.lon.toFixed(6)+"&travelmode="+encodeURIComponent(mode||"driving")
        }
        return ""
    }
    function shareSelectedPoint() { sharePoint(map.transitBoardPoint()) }
    function openOfflinePacks() { pageStack.push(Qt.resolvedUrl("OfflinePacksPage.qml"),{planner:onlinePlanner,stop:map.transitBoardPoint()}) }
    function shareCurrentPosition() {
        if (map.transitPosition.simulated) return
        if (!Progress.freshFix(map.transitPosition,Date.now(),100)) { map.requestSailNavLocation(); Toast.showLong(appInfo.localized("cmf_ui_83")); return }
        sharePoint(map.transitPosition)
    }
    function openExploreTools() {
        var tools = pageStack.push(Qt.resolvedUrl("ExploreToolsPage.qml"), { planner: onlinePlanner, routing: map.routing, mapPoint: map.transitBoardPoint(), mapPage: page })
        tools.personalClicked.connect(function() { page.openPersonalPlaces() })
        tools.departuresClicked.connect(page.openNearbyDepartures)
        tools.savedClicked.connect(function() { pageStack.pop(page, PageStackAction.Immediate); page.openSavedJourney() })
        tools.addPlaceClicked.connect(function() { pageStack.pop(page, PageStackAction.Immediate); map.startChoosingPosition(false) })
    }
    function openOnlinePlanner(endpoints, startEpoch, providerName, searchNow, timeMode) {
        if (endpoints.length!==2) return
        var key=transitKey(endpoints)
        var preferenceKey=transitPanel.comparing&&transitPanel.endpoints.length===2?transitPreferenceKey:transitKey(endpoints)
        if (!transitPanel.comparing && preferenceKey!==transitPreferenceKey) {
            onlinePlanner.resetPreferences()
            transitPreferenceKey=preferenceKey
        }
        lastAutomaticTransit=key
        if (endpoints[0].myPosition || endpoints[1].myPosition) map.requestSailNavLocation()
        var args = { endpoints: endpoints, planner: onlinePlanner, initialProvider: providerName || "", autoFind: !!searchNow || (!providerName && !(startEpoch>0)) }
        if (startEpoch && startEpoch > 0) { args.journeyDate = new Date(startEpoch); args.initialMode = timeMode===2?2:1 }
        var p = pageStack.push(Qt.resolvedUrl("TransitPlannerPage.qml"), args)
        p.nativeRouteRequested.connect(function(points) {
            if (page.onlineTransit) transitPanel.stop()
            page.nativeTransitFallback=true
            page.lastAutomaticTransit=page.transitKey(points)
            map.placePage.close()
            search.query = ""
            map.routing.planRoute(Routing.Transit, points)
        })
        p.routesReady.connect(function(points, mode, epoch) {
            page.nativeTransitFallback=false
            map.placePage.close()
            if (map.routing.navigating) map.routing.stopNavigation()
            else if (map.routing.active) map.routing.close()
            search.query = ""
            page.fullscreen = false
            transitPanel.openComparison(onlinePlanner.itineraries, points, mode, epoch)
        })
    }
    function openBookmarks() {
        pageStack.push(Qt.resolvedUrl("BookmarksPage.qml"))
    }
    function showRecording() {
        recordingPanel.open = true
    }

    objectName: "mapPage"
    allowedOrientations: Orientation.All
    cutoutMode: CutoutMode.AvoidLandscapeCutout
    backNavigation: false

    onMapIsDarkChanged: appSettings.applyMapAppearance(mapIsDark)
    onChoosingPositionChanged: {
        if (choosingPosition) {
            fullscreen = false
        } else {
            choosingRoutePoint = false
            pendingEndpointCommit = null
            choosingApiPoint = false
            choosingPersonalKey = ""
        }
    }
    // Navigation starts without the results of an earlier search, so the first tap on its search button
    // searches; quick search results leave the map when navigation ends.
    onNavigatingChanged: {
        quickSearch.expanded = false
        if (navigating) {
            fullscreen = false
            search.query = ""
        } else if (quickSearch.key !== "") {
            search.query = ""
        }
    }
    Component.onCompleted: {
        appSettings.applyMapAppearance(mapIsDark)
        map.routing.restoreSavedRoute()
        // A recording goes on after a restart.
        if (map.trackRecording)
            recordingNotification.publish()
    }
    Component.onDestruction: recordingNotification.close()

    Connections {
        target: map.routing
        onRouteReplacementRequested: if(page.onlineTransit)transitPanel.stop()
        onEndpointRequested: page.queueRouteEndpoint(type,true)
    }

    MapItem {
        id: map
        // Silica keeps landscape pages clear of the camera cutout, at the left in Landscape and the right in
        // LandscapeInverted; the map alone is drawn under it.
        anchors {
            fill: parent
            leftMargin: -leftInset
            rightMargin: -rightInset
        }
        leftInset: page.orientation === Orientation.Landscape ? page.notchDepth : 0
        rightInset: page.orientation === Orientation.LandscapeInverted ? page.notchDepth : 0
        // Keeps the scale line and attribution above the bottom row with its padding, or above the navigation
        // panel.
        focus: true
        transitGuiding: transitPanel.guiding
        bottomWidgetsOffset: mapSearchResults.visible ? page.height - mapSearchResults.y + page.buttonMargin
                           : page.onlineTransit ? transitPanel.height : page.navigating ? navigationBottomPanel.height
                           : bottomButtons.visible ? bottomButtons.height + 2 * page.buttonMargin : 0
        topWidgetsOffset: page.topControlsBottom
        // Routes are fitted into the map above the open sheets.
        viewportTopInset: journeyContext.visible ? journeyContext.y + journeyContext.height + page.buttonMargin : 0
        viewportBottomInset: page.onlineTransit ? transitPanel.height : page.navigating ? navigationBottomPanel.height
                            : mapSearchResults.visible && page.isPortrait ? page.height - mapSearchResults.y : page.bottomPanelsSize
        viewportLeftInset: page.onlineTransit || page.navigating ? 0 : Math.max(routePanel.leftInset, placePagePanel.leftInset, recordingPanel.leftInset)
    }

    // The navigation arrow appears only after a measured fix.
    Rectangle {
        id: approximateMarker
        readonly property point pixel: map.approximatePositionPixel
        visible: map.locationLost && !map.locationUnavailable && pixel.x >= 0 && pixel.y >= 0
                 && pixel.x < map.width && pixel.y < map.height
        width: Theme.iconSizeSmall
        height: width
        x: map.x + pixel.x - width / 2
        y: map.y + pixel.y - height / 2
        radius: width / 2
        color: Qt.rgba(0.1, 0.36, 0.66, 0.25)
        Accessible.name: map.approximatePositionLabel
        Rectangle {
            anchors.centerIn: parent
            width: parent.width / 2
            height: width
            radius: width / 2
            color: "#2468A6"
            border.width: Math.max(1, Theme.paddingSmall / 4)
            border.color: "#FFFFFF"
        }
    }
    Rectangle {
        visible: approximateMarker.visible && map.approximatePositionLabel.length > 0
        width: Math.min(previewLabel.implicitWidth + 2 * Theme.paddingSmall, page.width)
        height: previewLabel.implicitHeight + Theme.paddingSmall
        x: Math.max(0, Math.min(page.width - width, approximateMarker.x + (approximateMarker.width - width) / 2))
        y: approximateMarker.y + approximateMarker.height + height <= page.height
           ? approximateMarker.y + approximateMarker.height : approximateMarker.y - height
        radius: Theme.paddingSmall
        color: SailNavStyle.surface(Theme.colorScheme === Theme.LightOnDark)
        Label {
            id: previewLabel
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.paddingSmall
            text: map.approximatePositionLabel
            textFormat: Text.PlainText
            horizontalAlignment: Text.AlignHCenter
            truncationMode: TruncationMode.Fade
            font.pixelSize: SailNavStyle.detailSize()
        }
    }

    // Keep the outline centred on the place while the map pans, zooms or tilts.
    Item {
        readonly property point pixel: map.searchSelectionPixel
        visible: page.placeFromSearch && map.placePage.open && pixel.x >= 0 && pixel.y >= 0
                 && pixel.x < map.width && pixel.y < map.height
        width: Theme.iconSizeMedium * 1.25
        height: width
        x: map.x + pixel.x - width / 2
        y: map.y + pixel.y - height / 2
        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: "transparent"
            border.width: Math.max(2, Theme.paddingSmall / 2)
            border.color: "#FFFFFF"
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: Math.max(2, Theme.paddingSmall / 3)
            radius: width / 2
            color: "transparent"
            border.width: Math.max(2, Theme.paddingSmall / 2)
            border.color: SailNavStyle.ambienceInk(Theme.highlightColor, Qt.rgba(1, 1, 1, 1))
        }
    }

    TransitPlanner { id: onlinePlanner; Component.onCompleted: loadHereKey(false) }
    TransitMapOverlay {
        id: transitOverlay
        anchors.fill: map
        mapItem: map
        visible: page.onlineTransit && (transitPanel.guiding || (!page.navigating && !map.routing.building))
        selected: transitPanel.selected
        showAlternatives: transitPanel.comparing
        guiding: transitPanel.guiding
        activeOnMap: page.status === PageStatus.Active
    }
    Timer {
        id: fitTransitTimer
        interval: 220
        onTriggered: if (page.status===PageStatus.Active && transitPanel.visible && !page.navigating) { transitPanel.needsFit=false; map.fitTransitRoutes(transitPanel.endpoints,transitPanel.selected) }
    }
    Connections {
        target: pageStack
        onCurrentPageChanged: page.runPendingAction()
        onBusyChanged: page.runPendingAction()
    }
    Connections {
        target: map
        onNotice: Toast.showLong(message)
        onTransitRouteTapped: transitPanel.pick(index)
        onIsolinesNeedMaps: pageStack.push(Qt.resolvedUrl("MessageDialog.qml"), {
            title: appInfo.localized("downloader_update_maps"),
            message: appInfo.localized("isolines_activation_error_dialog"),
            acceptAction: function() { pageStack.push(Qt.resolvedUrl("MapsPage.qml")) }
        })
        onTrackRecordingChanged: {
            if (map.trackRecording)
                recordingNotification.publish()
            else
                recordingNotification.close()
        }
        onLocationLostChanged: if (map.trackRecording) recordingNotification.publish()
    }
    // Planning a route leaves fullscreen.
    Connections {
        target: map.routing
        onRouterTypeChanged: if (map.routing.routerType!==Routing.Transit) { page.lastAutomaticTransit=""; if(page.transitPreferenceKey)onlinePlanner.resetPreferences(); page.transitPreferenceKey=""; page.nativeTransitFallback=false }
        onPointsChanged: { if (map.routing.active) page.fullscreen = false; if (!map.routing.active) { page.lastAutomaticTransit=""; if(page.transitPreferenceKey)onlinePlanner.resetPreferences(); page.transitPreferenceKey=""; page.nativeTransitFallback=false } }
    }
    Connections {
        target: map.placePage
        onSwitchFullScreen: {
            if (map.routing.active || page.navigating || page.onlineTransit)
                return
            page.fullscreen = !page.fullscreen
            if (page.fullscreen) {
                map.placePage.close()
                // Every time, so that the way back isn't forgotten.
                Toast.showLong(appInfo.localized("long_tap_toast"))
            }
        }
        onChanged: {
            if (page.onlineTransit && map.placePage.open) { map.placePage.close(); return }
            if (!page.placeFromSearch)
                return
            if (!map.placePage.open)
                forgetSearchResult.restart()
            else if (!map.isSearchSelection())
                page.clearSearchSelection()
        }
    }
    // The close button and swipe report closedByUser right after the place page closes; else it was a map tap.
    Timer {
        id: forgetSearchResult
        interval: 100
        onTriggered: page.clearSearchSelection()
    }
    Connections {
        target: urlHandler
        onRouteRequested: page.runOnMap(function() { if (page.onlineTransit) transitPanel.stop(); map.routing.planRoute(routerType, points) })
        onMapShown: page.runOnMap(function() {})
        onSearchRequested: page.runOnMap(function() {
            search.query = query
            if (onMap)
                search.showOnMap()
            else
                page.openSearch()
        })
        onCrosshairRequested: page.runOnMap(function() {
            page.apiAppName = appName
            page.apiBackUrl = backUrl
            page.choosingApiPoint = true
            map.startChoosingPosition(false)
        })
        // The notification promises a save, so an empty recording is told.
        onStopTrackRecordingRequested: {
            if (map.trackRecording && !map.saveAndStopTrackRecording())
                Toast.show(appInfo.localized("track_recording_toast_nothing_to_save"))
        }
    }

    NavigationTopPanel {
        id: navigationTopPanel
        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
            // margin_half around the Android turn card.
            margins: page.buttonMargin
            // Clear the camera notch in portrait, like the Silica PageHeader does.
            topMargin: page.buttonMargin + page.topInset
        }
        visible: page.navigating && !page.choosingPosition
        navigation: map.routing.navigation
        locationStatus: !map.locationLost ? "" : appInfo.localized(map.locationUnavailable
                         ? "current_location_unknown_error_title" : "cmf_ui_83")
        landscape: page.isLandscape
    }

    Column {
        id: discoveryBar
        visible: !page.navigating && !page.onlineTransit && !page.choosingPosition && !page.fullscreen
                 && !map.placePage.open && !map.routing.active && !map.trackRecording
        anchors {
            top: parent.top
            topMargin: page.topInset + page.buttonMargin
            left: parent.left
            right: parent.right
            leftMargin:page.buttonMargin
            rightMargin:page.buttonMargin
        }
        spacing: Theme.paddingSmall

        Rectangle {
            width: parent.width
            height: Theme.itemSizeSmall
            radius: height / 2
            color: SailNavStyle.ambienceSurface(Theme.colorScheme === Theme.LightOnDark, Theme.highlightColor)
            border.color: SailNavStyle.outline(Theme.colorScheme === Theme.LightOnDark)
            border.width: 1
            Row {
                anchors.fill: parent
                spacing: Theme.paddingSmall
                Item {
                    id: discoverySearchIcon
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.itemSizeSmall
                    height: Theme.itemSizeSmall
                    Icon {
                        anchors.centerIn: parent
                        width: Theme.iconSizeMedium
                        height: width
                        source: "image://theme/icon-m-search"
                        color: SailNavStyle.ink(Theme.colorScheme === Theme.LightOnDark)
                    }
                }
                Label {
                    width: parent.width - discoverySearchIcon.width - 2 * parent.spacing
                           - (clearSearch.visible ? clearSearch.width : Theme.paddingMedium)
                    anchors.verticalCenter: parent.verticalCenter
                    text: search.query === "" ? appInfo.localized("cmf_where_to") : search.query
                    textFormat: Text.PlainText
                    truncationMode: TruncationMode.Fade
                    color: SailNavStyle.ink(Theme.colorScheme === Theme.LightOnDark)
                    font.pixelSize: SailNavStyle.bodySize()
                }
            }
            MouseArea {
                anchors.fill: parent
                Accessible.role: Accessible.Button
                Accessible.name: appInfo.localized("search")
                onClicked: page.openSearch()
            }
            IconButton {
                id: clearSearch
                visible: search.query !== ""
                anchors.right:parent.right; anchors.verticalCenter:parent.verticalCenter; width:Theme.itemSizeMedium; height:parent.height
                icon.source: "image://theme/icon-m-clear"
                Accessible.name: appInfo.localized("clear")
                onClicked: search.query = ""
            }
        }

        Row {
            width: parent.width; spacing: Theme.paddingSmall
            visible: search.query !== ""
            SailNavAction { primary:false; compact:true; overMap:true; width:(parent.width-2*parent.spacing)/3; text:appInfo.localized("search"); onClicked:page.openSearch() }
            SailNavAction { primary:search.hoursEpoch===0; compact:true; overMap:true; width:(parent.width-2*parent.spacing)/3; text:(search.hoursEpoch===0?"✓ ":"")+appInfo.localized("cmf_ui_38"); onClicked:search.hoursEpoch=search.hoursEpoch===0?-1:0 }
            SailNavAction { primary:search.hoursEpoch>0; compact:true; overMap:true; width:(parent.width-2*parent.spacing)/3; text:search.hoursEpoch>0?Qt.formatDateTime(new Date(search.hoursEpoch),"ddd hh:mm"):appInfo.localized("cmf_ui_39"); onClicked:{var d=pageStack.push(Qt.resolvedUrl("OpeningFilterPage.qml"),{epoch:search.hoursEpoch});d.accepted.connect(function(){search.hoursEpoch=d.selectedEpoch})} }
        }
        Flickable {
            width: parent.width
            height: Theme.itemSizeSmall
            contentWidth: categoryRow.width
            contentHeight: height
            flickableDirection: Flickable.HorizontalFlick
            clip: true
            Row {
                id: categoryRow
                spacing: Theme.paddingSmall
                Repeater {
                    model: [
                        { key: "cmf_restaurant", title:appInfo.localized("cmf_ui_53") },
                        { key: "cmf_cafe", title:appInfo.localized("cmf_ui_54") },
                        { key: "cmf_bar", title:appInfo.localized("cmf_ui_55") },
                        { key: "cmf_pub", title:appInfo.localized("cmf_ui_56") },
                        { key: "category_food", title: appInfo.localized("type.shop.supermarket") },
                        { key: "category_transport", title: appInfo.localized("category_transport") },
                        { key: "station-board", title: appInfo.localized("cmf_ui_57") },
                        { key: "category_pharmacy", title: appInfo.localized("category_pharmacy") },
                        { key: "category_parking", title: appInfo.localized("category_parking") },
                        { key: "category_tourism", title: appInfo.localized("type.tourism") }
                    ]
                    Rectangle {
                        width: categoryName.implicitWidth + 2 * Theme.paddingMedium
                        height: Theme.itemSizeSmall
                        radius: height / 2
                        color: categoryTap.pressed ? SailNavStyle.selected(Theme.colorScheme === Theme.LightOnDark)
                                                   : SailNavStyle.surface(Theme.colorScheme === Theme.LightOnDark)
                        border.color: SailNavStyle.outline(Theme.colorScheme === Theme.LightOnDark)
                        border.width: 1
                        Label {
                            id: categoryName
                            anchors.centerIn: parent
                            text: modelData.title
                            font.pixelSize: SailNavStyle.detailSize()
                            color: SailNavStyle.ink(Theme.colorScheme === Theme.LightOnDark)
                        }
                        MouseArea {
                            id: categoryTap
                            anchors.fill: parent
                            Accessible.name: modelData.title
                            Accessible.role: Accessible.Button
                            onClicked: {
                                if (modelData.key === "station-board") page.openNearbyDepartures()
                                else if (modelData.key === "explore-tools") page.openExploreTools()
                                else if (modelData.key === "personal") page.openPersonalPlaces()
                                else page.exploreCategory(modelData.key)
                            }
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id:journeyContext
        visible:(transitPanel.comparing || (map.routing.active && !page.navigating && !map.placePage.open)) && !page.choosingPosition
        z:2
        anchors { top:parent.top; topMargin:page.topInset+page.buttonMargin; left:parent.left; right:parent.right; leftMargin:page.buttonMargin; rightMargin:page.buttonMargin }
        height:journeyContextContent.height+2*Theme.paddingSmall
        radius:Theme.paddingMedium
        color:SailNavStyle.surface(Theme.colorScheme===Theme.LightOnDark)
        border.width:1; border.color:SailNavStyle.outline(Theme.colorScheme===Theme.LightOnDark)
        Column {
            id:journeyContextContent
            x:Theme.paddingMedium; y:Theme.paddingSmall; width:parent.width-2*x; spacing:Theme.paddingSmall/2
            Repeater {
                model:[{type:Routing.Start,icon:"location",label:appInfo.localized("cmf_origin")},{type:Routing.Finish,icon:"search",label:appInfo.localized("cmf_destination")}]
                BackgroundItem {
                    width:journeyContextContent.width-Theme.itemSizeMedium-Theme.paddingSmall; height:Theme.itemSizeSmall
                    onClicked:page.chooseRouteEndpoint(modelData.type)
                    Accessible.name:modelData.label+": "+page.endpointLabel(modelData.type)
                    CmfIcon {id:endpointIcon; name:modelData.icon; width:Theme.iconSizeSmallPlus; anchors.left:parent.left; anchors.verticalCenter:parent.verticalCenter}
                    Label {anchors.left:endpointIcon.right;anchors.leftMargin:Theme.paddingMedium;anchors.right:parent.right;anchors.verticalCenter:parent.verticalCenter;text:modelData.label+": "+page.endpointLabel(modelData.type);font.pixelSize:SailNavStyle.bodySize();color:Theme.primaryColor;textFormat:Text.PlainText;truncationMode:TruncationMode.Fade}
                }
            }
            RouteModeStrip {
                width:parent.width
                modes:[{mode:Routing.Vehicle,title:appInfo.localized("cmf_ui_1"),icon:"car"},{mode:Routing.Transit,title:appInfo.localized("cmf_ui_2"),icon:"train"},{mode:Routing.Pedestrian,title:appInfo.localized("cmf_ui_3"),icon:"walk"},{mode:Routing.Bicycle,title:appInfo.localized("cmf_ui_4"),icon:"bike"}]
                selected:transitPanel.comparing ? Routing.Transit : map.routing.modeSelected ? map.routing.routerType : -1
                onPicked: {
                    if (!transitPanel.comparing) {
                        map.routing.setRouterType(mode)
                    } else if (mode !== Routing.Transit && transitPanel.endpoints.length === 2) {
                        var points = transitPanel.endpoints.slice()
                        transitPanel.stop()
                        search.query = ""
                        map.routing.planRoute(mode, points)
                    }
                }
            }
        }
        BackgroundItem {
            width:Theme.itemSizeMedium; height:Theme.itemSizeMedium
            x:parent.width-width-Theme.paddingMedium
            y:Theme.paddingSmall+Theme.itemSizeSmall-height/2
            Accessible.name:appInfo.localized("cmf_swap_endpoints")
            Accessible.role:Accessible.Button
            enabled:!pageStack.busy && map.routing.pickType<0 && (transitPanel.comparing?transitPanel.endpoints.length===2:map.routing.canReverse)
            onClicked:page.swapRouteEndpoints()
            Canvas {
                anchors.centerIn:parent; width:Theme.iconSizeMedium; height:width
                readonly property color ink:SailNavStyle.ink(Theme.colorScheme===Theme.LightOnDark)
                opacity:parent.enabled?1:0.4
                onInkChanged:requestPaint()
                onPaint:{
                    var ctx=getContext("2d");ctx.clearRect(0,0,width,height);ctx.save();ctx.scale(width/24,height/24)
                    ctx.strokeStyle=ink;ctx.lineWidth=2;ctx.lineCap="round";ctx.lineJoin="round";ctx.beginPath()
                    ctx.moveTo(7,20);ctx.lineTo(7,4);ctx.moveTo(3,8);ctx.lineTo(7,4);ctx.lineTo(11,8)
                    ctx.moveTo(17,4);ctx.lineTo(17,20);ctx.moveTo(13,16);ctx.lineTo(17,20);ctx.lineTo(21,16)
                    ctx.stroke();ctx.restore()
                }
            }
        }
    }
    MapButton {
        id: mapLayersButton
        visible: !page.navigating && !page.choosingPosition && !page.fullscreen
        anchors {
            top: parent.top
            topMargin: journeyContext.visible ? journeyContext.y + journeyContext.height + page.buttonMargin : discoveryBar.visible ? discoveryBar.y + discoveryBar.height + page.buttonMargin : page.topInset + page.buttonMargin
            right: parent.right
            rightMargin: page.buttonMargin
        }
        source: Qt.resolvedUrl("cmf-icons/layers.svg")
        description: appInfo.localized("layers_title")
        highlighted: map.enabledLayers !== 0 || layersPanel.open
        onClicked: layersPanel.open = true
    }

    // Positions follow Android's layout-h400dp/map_buttons_layout_regular.xml and layout-land, in Silica sizes.
    Column {
        id: rightButtons
        visible: !page.choosingPosition && !page.fullscreen
        anchors {
            right: parent.right
            rightMargin: page.buttonMargin
            // Portrait: map_buttons_bottom_margin plus the padding from the bottom edge. Landscape: my position
            // is in the bottom right corner. While navigating: above the navigation panel.
            bottom: page.onlineTransit ? transitPanel.top : page.navigating && page.isPortrait ? navigationBottomPanel.top : parent.bottom
            bottomMargin: page.isPortrait && !page.navigating && !page.onlineTransit ? 3 * myPositionButton.size : page.buttonMargin
        }
        spacing: page.buttonMargin
        transform: Translate {
            id: rightButtonsShift
            y: page.onlineTransit ? 0 : -Math.max(0, page.bottomPanelsSize - (page.height - rightButtons.y - rightButtons.height)
                            + page.buttonMargin)
        }

        // Buttons pushed above the top controls are hidden. Only faded out, so that the
        // column keeps its layout.
        function fits(button) {
            return y + button.y + rightButtonsShift.y >= page.topControlsBottom + page.buttonMargin
        }

        MapButton {
            id: zoomInButton
            anchors.right: parent.right
            visible: appSettings.zoomButtons
            enabled: rightButtons.fits(zoomInButton)
            opacity: enabled ? 1.0 : 0.0
            source: Qt.resolvedUrl("cmf-icons/plus.svg")
            description: appInfo.localized("zoom_in")
            onClicked: map.zoomIn()
        }
        MapButton {
            id: zoomOutButton
            anchors.right: parent.right
            visible: appSettings.zoomButtons
            enabled: rightButtons.fits(zoomOutButton)
            opacity: enabled ? 1.0 : 0.0
            source: Qt.resolvedUrl("cmf-icons/minus.svg")
            description: appInfo.localized("zoom_out")
            onClicked: map.zoomOut()
        }
        // A wider gap between the zoom buttons and my position in portrait.
        Item {
            visible: zoomOutButton.visible && page.isPortrait
            width: 1
            height: Theme.paddingLarge
        }
        Row {
            id: positionButtons
            anchors.right: parent.right
            spacing: Theme.paddingSmall
            enabled: rightButtons.fits(positionButtons)
            opacity: enabled ? 1.0 : 0.0
            NavigationVoiceButton {
                size: Theme.itemSizeSmall
                anchors.verticalCenter: parent.verticalCenter
                visible: appInfo.voiceSupported && (page.navigating || transitPanel.guiding)
                routing: map.routing
                onSettingsRequested: page.openVoiceSettings()
            }

            MapButton {
                id: myPositionButton
                readonly property var icons: ["location", "location-off", "location", "location-follow", "location-rotate"]
                description: appInfo.localized("core_my_position")
                source: Qt.resolvedUrl("cmf-icons/" + (icons[map.myPositionMode] || "location") + ".svg")
                highlighted: map.myPositionMode === MapItem.Follow || map.myPositionMode === MapItem.FollowAndRotate
                busy: map.myPositionMode === MapItem.PendingPosition && !map.locationUnavailable
                onClicked: map.switchMyPositionMode()
            }
        }
    }

    MapSearchResults {
        id: mapSearchResults
        visible: discoveryBar.visible && search.query.trim() !== "" && resultCount > 0
                 && height + page.topControlsBottom + 2 * page.buttonMargin < bottomButtons.y
        anchors.left: parent.left
        anchors.leftMargin: page.buttonMargin
        anchors.bottom: bottomButtons.top
        anchors.bottomMargin: page.buttonMargin
        width: Math.max(0, Math.min(parent.width - rightButtons.width - 3 * page.buttonMargin,
                                    Theme.itemSizeExtraLarge * 4))
        maximumListHeight: Math.max(0, Math.min(page.height / 4,
            bottomButtons.y - page.topControlsBottom - 3 * page.buttonMargin - Theme.itemSizeSmall))
        searchModel: search
        onResultPicked: if (search.activate(row)) page.showSearchSelection(true)
    }

    // Spread over at most about six buttons' width, inset by another margin in portrait, like map_buttons_bottom
    // on Android.
    Row {
        id: bottomButtons
        readonly property real inset: page.buttonMargin * (page.isPortrait ? 2 : 1)

        visible: !page.navigating && !page.onlineTransit && !page.choosingPosition && !page.fullscreen
        // Positioned by x: switching between left and horizontalCenter anchors on rotation can leave both set.
        x: page.isPortrait ? (parent.width - width) / 2 : inset
        anchors {
            bottom: parent.bottom
            bottomMargin: page.buttonMargin
        }
        spacing: Math.max(Theme.paddingSmall,(Math.min(parent.width, 6 * menuButton.width) - 2 * inset - 4 * menuButton.width) / 3)

        MapButton {
            square: true
            source: Qt.resolvedUrl("cmf-icons/home.svg")
            description: appInfo.localized("cmf_ui_31")
            onClicked: page.openPersonalPlaces()
        }
        MapButton {
            square: true
            source: Qt.resolvedUrl("cmf-icons/star.svg")
            description: appInfo.localized("bookmarks")
            onClicked: page.openBookmarks()
        }
        MapButton {
            square:true
            source:Qt.resolvedUrl("cmf-icons/share.svg")
            description:appInfo.localized("cmf_ui_52")
            onClicked:page.shareCurrentPosition()
            onHeld:{if(Progress.freshFix(map.transitPosition,Date.now(),100)&&!map.transitPosition.simulated){Clipboard.text=ShareText.url(map.transitPosition);Toast.showLong("Location link copied")}else{map.requestSailNavLocation();Toast.showLong(appInfo.localized("cmf_ui_83"))}}
        }
        MapButton {
            id: menuButton
            square: true
            source: Qt.resolvedUrl("cmf-icons/menu.svg")
            description: appInfo.localized("menu")
            onClicked: page.openSailNavSettings()

            // Map updates are waiting; without them a dot tells of a recording.
            // Placed like the Material badge with the offsets of MapButtonsController, relative to the button.
            Rectangle {
                // Not badgeLabel.visible: a child of a hidden item is never visible.
                readonly property bool counted: downloads.updateCount > 0

                visible: counted || map.trackRecording
                x: parent.width * 35 / 48 - width / 2
                y: parent.height * 9 / 48 - height / 2
                width: counted ? Math.max(height, badgeLabel.implicitWidth + Theme.paddingMedium) : height
                height: counted ? parent.height / 3 : parent.height / 8
                radius: height / 2
                color: SailNavStyle.selected(Theme.colorScheme===Theme.LightOnDark)

                Label {
                    id: badgeLabel
                    visible: parent.counted
                    anchors.centerIn: parent
                    text: downloads.updateCount
                    font.pixelSize: SailNavStyle.detailSize()
                    font.bold: true
                }
            }
        }
    }

    // Under the navigation panel while navigating.
    MapButton {
        id: recordingButton
        anchors {
            top: page.navigating ? navigationTopPanel.top : parent.top
            topMargin: (page.navigating ? navigationTopPanel.rightHeight : page.topInset) + page.buttonMargin
            right: parent.right
            rightMargin: page.buttonMargin
        }
        visible: map.trackRecording && !page.fullscreen
        highlighted: true
        source: Qt.resolvedUrl("../../icons/menu/ic_track_recording_status.svg")
        description: appInfo.localized("track_recording")
        onClicked: recordingPanel.open = !recordingPanel.open

        SequentialAnimation on opacity {
            running: recordingButton.visible && Qt.application.active
            loops: Animation.Infinite
            NumberAnimation { to: 0.4; duration: 800 }
            NumberAnimation { to: 1.0; duration: 800 }
        }
    }

    Notification {
        id: recordingNotification
        appName: "AtlasFish"
        appIcon: appInfo.name
        // Without a position the recording stalls.
        summary: map.locationLost ? appInfo.localized("current_location_unknown_error_title")
                                  : appInfo.localized("track_recording")
        body: map.locationLost ? appInfo.localized("dialog_routing_location_turn_wifi") : ""
        remoteActions: [Notifications.openApp(),
                        Notifications.action("stop", appInfo.localized("track_recording_stop_and_save"),
                                             "stopTrackRecording")]
    }

    // Keep all category shortcuts in reach, including on narrow screens.
    Column {
        anchors {
            left: parent.left
            bottom: navigationBottomPanel.top
            margins: page.buttonMargin
        }
        width: Math.max(navigationSearchButton.size, parent.width - 3 * page.buttonMargin
                        - (rightButtons.visible ? positionButtons.width : 0))
        visible: page.navigating && !page.onlineTransit && !page.choosingPosition
        spacing: Theme.paddingSmall

        // The first tap offers categories to show on the map, the next opens search; a shown category or another
        // query is cleared.
        Flow {
            width: parent.width
            spacing: Theme.paddingSmall

            MapButton {
                id: navigationSearchButton
                // A search left from before navigation clears with a tap, so it shows the clear icon like
                // ic_routing_search_off on Android.
                source: quickSearch.key !== "" ? quickSearch.icon(quickSearch.key)
                      : search.query !== "" ? "image://theme/icon-m-clear" : "image://theme/icon-m-search"
                monochrome: quickSearch.key === ""
                description: appInfo.localized("search")
                highlighted: search.query !== "" || quickSearch.expanded
                onClicked: {
                    if (search.query !== "") {
                        search.query = ""
                    } else if (quickSearch.expanded) {
                        quickSearch.expanded = false
                        page.openSearch()
                    } else {
                        quickSearch.expanded = true
                    }
                }
            }
            Repeater {
                model: quickSearch.expanded ? quickSearch.keys : []

                MapButton {
                    source: quickSearch.icon(modelData)
                    monochrome: false
                    description: appInfo.localized(modelData)
                    onClicked: quickSearch.start(modelData)
                }
            }
        }
        MapButton {
            source: "image://theme/icon-m-favorite"
            description: appInfo.localized("bookmarks")
            onClicked: page.openBookmarks()
        }
    }

    NavigationBottomPanel {
        id: navigationBottomPanel
        anchors {
            left: parent.left
            bottom: parent.bottom
        }
        width: page.isPortrait ? parent.width : Math.round(parent.width * 0.48)
        radius: page.isPortrait ? 0 : Theme.paddingLarge
        visible: page.navigating && !page.onlineTransit
        navigation: map.routing.navigation
        locationAvailable: !map.locationLost
        routing: map.routing
        onStopClicked: map.routing.stopNavigation()
        onSettingsClicked: page.openSailNavSettings()
        onVoiceSettingsClicked: page.openVoiceSettings()
        onOverviewClicked: page.openDrivingOverview()
        onOriginChangeRequested: page.chooseRouteEndpoint(Routing.Start)
        onDestinationChangeRequested: page.chooseRouteEndpoint(Routing.Finish)
        onSwapRequested: page.swapRouteEndpoints()
        recording: map.trackRecording
        onRecordClicked: {
            if (map.trackRecording) page.showRecording()
            else map.startTrackRecording()
        }
    }

    QtObject {
        id: quickSearch

        // The SearchWheel categories on Android, as search::DisplayedCategories keys.
        readonly property var keys: ["category_fuel", "category_parking", "cmf_restaurant", "cmf_cafe", "cmf_bar", "cmf_pub",
                                     "category_atm"]
        property string key
        property string query
        property bool expanded

        function icon(categoryKey) {
            return Icons.category(categoryKey, Theme.colorScheme === Theme.LightOnDark)
        }
        function start(categoryKey) {
            var categories = search.categories()
            for (var i = 0; i < categories.length; ++i) {
                if (categories[i].key === categoryKey) {
                    search.searchCategory(categories[i].name, false /* addToHistory */)
                    key = categoryKey
                    query = search.query
                    break
                }
            }
            expanded = false
        }

        onExpandedChanged: if (expanded) collapseTimer.restart()
    }
    // The categories fold away by themselves, after the Android delay.
    Timer {
        id: collapseTimer
        interval: 5000
        onTriggered: quickSearch.expanded = false
    }
    // Another query, from the search page or a cleared one, ends the category search.
    Connections {
        target: search
        onQueryChanged: if (search.query !== quickSearch.query) quickSearch.key = ""
    }
    Rectangle {
        id: onMapDownloader

        readonly property var country: map.currentCountry
        readonly property bool busy: Downloads.busy(country.status)

        visible: !!country.countryId && !page.navigating && !page.choosingPosition && page.bottomPanelsSize === 0
                 && routePanel.visibleSize === 0
        anchors.centerIn: parent
        // As wide as the Android onmap_downloader with its 180dp button and margin_base padding, or wider for
        // the Silica button.
        width: Math.min(parent.width - 2 * Theme.horizontalPageMargin,
                        Math.max(180 * page.androidDp, downloadButton.implicitWidth) + 2 * downloaderColumn.x)
        height: downloaderColumn.height + 2 * downloaderColumn.x
        radius: 14 * page.androidDp
        color: SailNavStyle.surface(Theme.colorScheme===Theme.LightOnDark)

        Column {
            id: downloaderColumn
            x: 16 * page.androidDp
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - 2 * x
            spacing: Theme.paddingMedium

            Label {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: onMapDownloader.country.name || ""
                font.pixelSize: SailNavStyle.titleSize()
                color: SailNavStyle.accent(Theme.colorScheme===Theme.LightOnDark)
                wrapMode: Text.Wrap
            }
            Label {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: onMapDownloader.country.status === CountriesModel.Error
                      ? appInfo.localized("country_status_download_failed")
                      : onMapDownloader.country.size || ""
                color: onMapDownloader.country.status === CountriesModel.Error ? Theme.errorColor
                                                                               : SailNavStyle.accent(Theme.colorScheme===Theme.LightOnDark)
            }
            ProgressBar {
                width: parent.width
                visible: onMapDownloader.busy
                indeterminate: onMapDownloader.country.status !== CountriesModel.Downloading
                value: onMapDownloader.country.progress || 0
            }
            Button {
                id: downloadButton
                anchors.horizontalCenter: parent.horizontalCenter
                text: onMapDownloader.busy ? appInfo.localized("cancel")
                    : onMapDownloader.country.status === CountriesModel.Error ? appInfo.localized("downloader_retry")
                    : appInfo.localized("downloader_download_map")
                onClicked: Downloads.toggle(pageStack, map, onMapDownloader.country)
            }
        }
    }

    // The core draws the cross in the middle of the map; this bar explains it.
    Rectangle {
        id: positionChooser

        property bool invalidPosition

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
        }
        height: chooserColumn.height + 2 * Theme.paddingMedium + page.topInset
        visible: page.choosingPosition
        color: Theme.overlayBackgroundColor
        onVisibleChanged: invalidPosition = false

        PanelBackground {
            anchors.fill: parent
        }

        IconButton {
            id: chooserCancel
            anchors {
                left: parent.left
                verticalCenter: chooserColumn.verticalCenter
            }
            icon.source: "image://theme/icon-m-cancel"
            onClicked: {
                if (page.choosingRoutePoint)
                    map.routing.cancelPick()
                map.stopChoosingPosition()
            }
        }

        Column {
            id: chooserColumn
            anchors {
                left: chooserCancel.right
                right: chooserDone.left
                bottom: parent.bottom
                bottomMargin: Theme.paddingMedium
            }
            spacing: Theme.paddingSmall

            Label {
                width: parent.width
                text: page.choosingPersonalKey !== "" ? "Choose " + (page.choosingPersonalKey === "home" ? "Home" : "Work") : page.choosingApiPoint && page.apiAppName !== "" ? page.apiAppName
                    : appInfo.localized(page.choosingRoutePoint || page.choosingApiPoint ? "choose_on_map"
                                                                                       : "editor_add_select_location")
                color: SailNavStyle.accent(Theme.colorScheme===Theme.LightOnDark)
                font.pixelSize: SailNavStyle.titleSize()
                truncationMode: TruncationMode.Fade
            }
            Label {
                width: parent.width
                text: {
                    if (positionChooser.invalidPosition)
                        return appInfo.localized("message_invalid_feature_position")
                    if (page.choosingPersonalKey !== "" || page.choosingRoutePoint || page.choosingApiPoint)
                        return appInfo.localized("choose_point_on_map_hint")
                    return appInfo.localized("editor_focus_map_on_location")
                }
                color: positionChooser.invalidPosition ? Theme.errorColor : SailNavStyle.accent(Theme.colorScheme===Theme.LightOnDark)
                font.pixelSize: SailNavStyle.detailSize()
                wrapMode: Text.Wrap
            }
        }

        IconButton {
            id: chooserDone
            anchors {
                right: parent.right
                verticalCenter: chooserColumn.verticalCenter
            }
            icon.source: "image://theme/icon-m-acknowledge"
            onClicked: {
                // Sailfish has no app results: the position is copied, and passed to the app's back link if any.
                if (page.choosingApiPoint) {
                    var chosen = map.confirmChosenPosition(false)
                    var ll = chosen[0].toFixed(6) + "," + chosen[1].toFixed(6)
                    ClipboardHelper.copy(ll)
                    if (page.apiBackUrl !== "")
                        Qt.openUrlExternally(page.apiBackUrl + (page.apiBackUrl.indexOf("?") >= 0 ? "&" : "?")
                                             + "ll=" + ll)
                    return
                }
                    if (page.choosingPersonalKey !== "") {
                        var key = page.choosingPersonalKey
                        var chosenPersonal = map.confirmChosenPosition(false)
                        if (chosenPersonal.length === 2 && onlinePlanner.setPersonalPlace(key, map.describeSailNavPoint(chosenPersonal[0],chosenPersonal[1]))) Toast.showLong("Saved " + (key === "home" ? "Home" : "Work"))
                        else Toast.showLong("Could not save the selected location.")
                        page.openPersonalPlaces()
                        return
                    }
                if (page.choosingRoutePoint) {
                    page.finishRouteMapPick()
                    return
                }
                var position = map.confirmChosenPosition()
                positionChooser.invalidPosition = position.length === 0
                if (!positionChooser.invalidPosition)
                    pageStack.push(Qt.resolvedUrl("CategoryPage.qml"), { lat: position[0], lon: position[1] })
            }
        }
    }

    // Lives with the map so the last query and its results come back when search is reopened.
    SearchModel {
        id: search
        highlightColor: SailNavStyle.accent(Theme.colorScheme===Theme.LightOnDark)
    }

    PlacePagePanel {
        id: placePagePanel
        placePage: map.placePage
        routing: map.routing
        map: page.mapItem
        onShareRequested:page.shareSelectedPoint()
        onDeparturesRequested:page.openNearbyDepartures()
        onAddPlaceClicked: map.startChoosingPosition(false)
        onDirectionClicked: directionOverlay.shown = true
        onClosedByUser: {
            if (page.placeFromSearch) {
                forgetSearchResult.stop()
                page.clearSearchSelection()
                if (!page.mapSearchSelection)
                    page.openSearch()
            }
        }
    }

    TrackRecordingPanel {
        id: recordingPanel
        map: page.mapItem
    }

    Timer { id:fitNativeTimer;interval:180;onTriggered:if(routePanel.shouldShow&&map.routing.built&&!map.routing.building)map.fitNativeRoute() }
    RoutePanel {
        id: routePanel
        suppressed: page.onlineTransit
        sharedHeader:journeyContext.visible
        maximumHeight: Math.max(Theme.itemSizeLarge*2,page.height-page.topInset-(journeyContext.visible?journeyContext.height:0)-Theme.itemSizeMedium*1.4)
        collapsedHeight: page.height*(page.isPortrait?0.36:0.60)
        onFitRequested:fitNativeTimer.restart()
        onOnlinePlannerClicked: page.openOnlinePlanner(endpoints)
        onShareRequested: page.shareCurrentRoute()
        onOverviewRequested: page.openDrivingOverview()
        routing: map.routing
        placePage: map.placePage
        onSearchClicked: {if(map.routing.pickType>=0)page.chooseRouteEndpoint(map.routing.pickType);else page.openSearch()}
        onBookmarksClicked: page.openBookmarks()
        onChooseOnMapClicked: {
            page.choosingRoutePoint = true
            map.startChoosingPosition(false)
        }
    }

    Timer { id:refreshTransitOptions; interval:120; repeat:false; onTriggered:{if(pageStack.busy||page.status!==PageStatus.Active){restart();return}if(transitPanel.comparing&&!onlinePlanner.busy)page.openOnlinePlanner(transitPanel.endpoints,transitPanel.searchMode===0?0:transitPanel.searchEpoch,transitPanel.journey&&!transitPanel.journey.offline?transitPanel.journey.provider:"",true,transitPanel.searchMode)} }
    OnlineTransitPanel {
        id: transitPanel
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        maximumHeight: Math.max(Theme.itemSizeLarge * 2, page.height - Theme.itemSizeMedium * 1.6
            - Math.max(page.topInset, navigationTopPanel.visible ? navigationTopPanel.y + navigationTopPanel.height : 0,
                       journeyContext.visible ? journeyContext.y + journeyContext.height : 0))
        collapsedHeight: page.height * (page.isPortrait ? (guiding ? 0.30 : 0.36) : 0.58)
        mapItem: map
        planner: onlinePlanner
        showVoiceControl: !positionButtons.enabled
        onOriginChangeRequested: page.chooseRouteEndpoint(Routing.Start)
        onDestinationChangeRequested: page.chooseRouteEndpoint(Routing.Finish)
        onSwapRequested: page.swapRouteEndpoints()
        onMappedRoutesChanged: {
            if (!transitOverlay || !map) return
            transitOverlay.clear()
            map.setTransitRoutes(mappedRoutes)
        }
        onRouteOverlayChanged: map.setTransitPickEnabled(comparing)
        onOverviewRequested: map.fitTransitRoutes(transitPanel.endpoints,transitPanel.selected)
        onComparingChanged: map.setTransitPickEnabled(comparing)
        onStopped: { page.transitPreferenceKey=""; onlinePlanner.resetPreferences() }
        onFitRequested: {transitPanel.needsFit=true;fitTransitTimer.restart()}
        onPreferencesRequested: {
            var d=pageStack.push(Qt.resolvedUrl("TransitPreferencesPage.qml"),{planner:onlinePlanner})
            d.accepted.connect(function(){refreshTransitOptions.restart()})
        }
        onScheduleRequested: page.openOnlinePlanner(endpoints,transitPanel.journey && transitPanel.journey.networkOnly ? 0 : Math.max(Date.now(),transitPanel.journey?transitPanel.journey.departureEpoch:0),transitPanel.journey && !transitPanel.journey.offline ? transitPanel.journey.provider : "")
        onOtherServiceRequested: page.openOnlinePlanner(transitPanel.endpoints,transitPanel.searchMode===0?0:transitPanel.searchEpoch,provider,true,transitPanel.searchMode)
        onTimeShiftRequested: page.openOnlinePlanner(transitPanel.endpoints, Math.max(Date.now(), transitPanel.journey.departureEpoch + minutes*60000),transitPanel.journey.provider)
        onBoardRequested: {
            if (transitPanel.journey && transitPanel.journey.localTimetable)
                pageStack.push(Qt.resolvedUrl("OfflineBoardsPage.qml"), { planner: onlinePlanner, stop: stop, preferredPack: transitPanel.journey.localPack })
            else if (transitPanel.journey && transitPanel.journey.provider === "Transitous") page.openStationBoard(stop,line,direction)
            else if (transitPanel.journey && transitPanel.journey.provider === "TfL") page.openStationBoard(stop,line,direction)
            else if (transitPanel.journey && transitPanel.journey.provider === "TMB") page.openStationBoard(stop,line,direction)
            else page.openStationBoard(stop,"","")
        }
        onTimelineRequested: pageStack.push(Qt.resolvedUrl("JourneyTimelinePage.qml"), { controller: transitPanel })
        onVoiceRequested: page.openVoiceSettings()
        onShareRequested:page.shareCurrentRoute()
    }
    ShareAction {
        id:nativeShare
        mimeType:"text/plain"
        title:sharePanel.title
        resources:[Share.textResource(sharePanel.payload,sharePanel.title)]
    }
    MapPanel {
        id:sharePanel
        z:10
        title:appInfo.localized("cmf_ui_45")
        closesOnPressOutside:true
        swipeable:true
        onSwipedAway:open=false
        property string payload:""
        property var point:({})
        property var points:[]
        property string mode:""
        SailNavAction {x:Theme.horizontalPageMargin;width:parent.width-2*x;text:appInfo.localized("cmf_ui_46");onClicked:{sharePanel.open=false;nativeShare.trigger()}}
        Row {x:Theme.horizontalPageMargin;width:parent.width-2*x;spacing:Theme.paddingSmall
            SailNavAction {width:(parent.width-parent.spacing)/2;primary:false;text:appInfo.localized("cmf_ui_48");onClicked:{Clipboard.text=sharePanel.payload;sharePanel.open=false;Toast.showLong(appInfo.localized("cmf_ui_94"))}}
            SailNavAction {width:(parent.width-parent.spacing)/2;primary:false;text:appInfo.localized("cmf_ui_47");enabled:Progress.validPoint(sharePanel.point);onClicked:{Clipboard.text=page.externalRouteUrl(sharePanel.points,sharePanel.mode)||ShareText.url(sharePanel.point);sharePanel.open=false;Toast.showLong(appInfo.localized("cmf_ui_95"))}}
        }
    }
    MapPanel {
        id: layersPanel
        title: appInfo.localized("cmf_ui_59")
        closesOnPressOutside: true
        swipeable: true
        onSwipedAway: open = false

        Grid {
            x:Theme.horizontalPageMargin; width:parent.width-2*x; columns:2; spacing:Theme.paddingSmall
            Repeater {
                model:[{mode:MapItem.Walking,name:"Walking",icon:"walk"},{mode:MapItem.Cycling,name:"Cycling",icon:"bike"},{mode:MapItem.Driving,name:"Driving",icon:"car"},{mode:MapItem.PublicTransport,name:"Public transport",icon:"train"}]
                SailNavAction { width:(parent.width-parent.spacing)/2; primary:map.mapMode===modelData.mode; text:modelData.name; onClicked:map.mapMode=modelData.mode }
            }
        }
        Column {
            width: parent.width

            TextSwitch {
                text: appInfo.localized("mode_option_transitlines")
                visible: map.mapMode === MapItem.PublicTransport
                automaticCheck: false
                checked: (map.enabledLayers & (1 << MapItem.TransitLines)) !== 0
                onClicked: map.setLayerEnabled(MapItem.TransitLines, !checked)
            }

            Repeater {
                model: [
                    { layer: MapItem.Outdoor, text: "layers_option_outdoor" },
                    { layer: MapItem.ContourLines, text: "layers_option_contour-lines" },
                    { layer: MapItem.Buildings3d, text: "layers_option_buildings-3d" }
                ]

                TextSwitch {
                    text: appInfo.localized(modelData.text)
                    automaticCheck: false
                    checked: (map.enabledLayers & (1 << modelData.layer)) !== 0
                    onClicked: {
                        var enable = !checked
                        map.setLayerEnabled(modelData.layer, enable)
                        if (enable && modelData.layer === MapItem.ContourLines && map.isolinesNeedZoom())
                            Toast.show(appInfo.localized("isolines_toast_zooms_1_10"))
                    }
                }
            }
        }
    }

    // Last, to cover the map and all panels.
    DirectionOverlay {
        id: directionOverlay
        placePage: map.placePage
    }
}
