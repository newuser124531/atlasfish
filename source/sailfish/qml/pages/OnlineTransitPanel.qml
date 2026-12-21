import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as SailNavStyle
import "JourneyProgress.js" as Progress
import "RemainingRoute.js" as Remaining
import "Reoptimisation.js" as Reopt
import "JourneySummary.js" as Summary
import "OfflineTimetable.js" as Local

Rectangle {
    id: panel
    property QtObject mapItem
    property QtObject planner
    property var routes: []
    property var endpoints: []
    property int selected: 0
    property bool comparing: false
    property bool guiding: false
    property bool showVoiceControl: false
    property bool expanded: false
    property int legIndex: 0
    property bool boarded: false
    property bool walkStarted: false
    property bool walkAttempted: false
    property bool walkFollowing: false
    property bool manualStart: false
    property int passedStops: 0
    property var stopEvidence: ({passed:0,count:0,last:0})
    property bool keepOfflineProgress: false
    readonly property string walkConnectionWarning: guiding && mapItem ? Progress.walkingRisk(journey,legIndex,mapItem.routing.navigation,now,walkFollowing && mapItem.routing.navigating) : ""
    readonly property string connectionWarning: Progress.connectionIssue(journey, legIndex, boarded) || walkConnectionWarning
    property bool warned: false
    property bool refreshing: false
    property bool refreshBlocked: false
    property bool automaticRequest: false
    property bool missedAlerted: false
    property bool offlineConfirmed: false
    property int offlineStartLeg: 0
    property bool stale: !!journey && (journey.offline || now - journey.updatedEpoch > 5*60000)
    property bool replanning: false
    property bool automaticReplan: false
    property double lastReplanAttempt: 0
    property var proposedRoutes: []
    property var proposedEndpoints: []
    property bool refreshChangedRoute: false
    property var replanEndpoints: []
    property string info: ""
    property double now: Date.now()
    property real maximumHeight: 400
    property real collapsedHeight: maximumHeight
    property bool sheetExpanded: false
    readonly property var shownRoutes: {
        if (!comparing || !routes.length) return []
        if (!sheetExpanded) return [Math.max(0,Math.min(selected,routes.length-1))]
        var indices=[]
        for(var i=0;i<routes.length;i++) indices.push(i)
        return indices
    }
    function toggleSheet(value) {
        if ((!comparing && !guiding) || sheetExpanded===value) return
        sheetExpanded=value
        expanded=value && guiding
        body.contentY=0
        // During guidance preserve the user's map camera and GPS following; the
        // map viewport insets already track the sheet height.
        if (comparing) fitRequested()
    }
    function locationStatus() {
        return Progress.locationStatus(mapItem.transitPosition,now,100,function(k,args){return appInfo.localized(k,args||[])})
    }
    function legDuration(item) {
        return Summary.durationLabel(item,function(k,args){return appInfo.localized(k,args||[])},!!(journey && journey.networkOnly)||!!(item&&item.estimatedWalk))
    }
    readonly property var journey: selected >= 0 && selected < routes.length ? routes[selected] : null
    readonly property var leg: journey && legIndex < journey.legs.length ? journey.legs[legIndex] : null
    readonly property bool freshFix: !!mapItem && Progress.freshFix(mapItem.transitPosition, now, 100)
    readonly property bool readyToStart: !!journey && endpoints.length === 2 && (journey.networkOnly ? journey.legs.length > 0 : journey.offline
        ? offlineConfirmed && offlineStartLeg >= 0 && offlineStartLeg < journey.legs.length
        : !connectionWarning && freshFix && journey.departureEpoch - now < 30*60000 && journey.departureEpoch > now-5*60000 && journey.arrivalEpoch > now && distance(mapItem.transitPosition, endpoints[0]) <= 350)
    // The native pedestrian line handles the active walk; the other future legs stay visible.
    readonly property var mappedRoutes: Remaining.routes(routes, selected, guiding, legIndex, passedStops,
        !!leg && leg.walk && !!mapItem && mapItem.routing.navigating)
    signal shareRequested()
    signal overviewRequested()
    signal routeOverlayChanged()
    signal fitRequested()
    signal stopped()
    signal scheduleRequested(var endpoints)
    signal otherServiceRequested(string provider)
    signal preferencesRequested()
    signal originChangeRequested()
    signal destinationChangeRequested()
    signal swapRequested()
    property bool needsFit:false
    property int searchMode:0
    property double searchEpoch:0
    readonly property bool dark: Theme.colorScheme === Theme.LightOnDark
    readonly property bool showOtherService: comparing && !!journey && !journey.offline && (journey.provider === "HERE" || journey.provider === "Transitous")
    signal voiceRequested()
    signal boardRequested(var stop, string line, string direction)
    signal timelineRequested()
    signal timeShiftRequested(var endpoints, int minutes)
    function canChangeLeg(i) {
        return !!journey && !journey.offline && !planner.busy && i >= 0 && i < journey.legs.length && !journey.legs[i].walk && (!guiding || i > legIndex || (i === legIndex && !boarded && !!leg && !leg.walk))
    }
    function alternativeFits(i, alt) {
        return canChangeLeg(i) && !!Progress.replacement(journey,i,alt,now,guiding,legIndex,boarded,stale)
    }
    function changeDeparture(i, alt) {
        updateClock()
        if (!canChangeLeg(i)) return false
        var result = Progress.replacement(journey,i,alt,now,guiding,legIndex,boarded,stale)
        if (!result) return false
        var values = routes.slice(0); values[selected] = result; routes = values
        routeOverlayChanged()
        if (guiding && i === legIndex) { boarded = false; warned = false; passedStops = 0; stopEvidence = ({passed:0,count:0,last:0}); missedAlerted = false }
        info = "Departure changed. Confirm the platform and onward connections."
        checkpoint()
        return true
    }
    function checkpoint() {
        if (!keepOfflineProgress || !journey || !guiding) return
        if (!planner.saveJourneyAt(journey, endpoints, legIndex)) {
            keepOfflineProgress = false
            info = "Could not update offline progress. Your current journey remains available."
        }
    }
    function saveOffline() {
        if (!journey) return
        var ok = planner.saveJourneyAt(journey, endpoints, guiding ? legIndex : 0)
        if (ok && guiding) keepOfflineProgress = true
        info = ok ? (guiding ? "Progress saved." : "Journey saved.") : "Could not save this itinerary."
    }
    visible: comparing || guiding
    color: SailNavStyle.surface(Theme.colorScheme === Theme.LightOnDark)
    readonly property real naturalSheetHeight: header.height + bodyColumn.height + footer.height + Theme.paddingSmall
    readonly property real minimumSheetHeight: header.height + footer.height + (comparing && !sheetExpanded ? Math.max(Theme.itemSizeSmall,choices.height) : Theme.itemSizeSmall)
    readonly property real targetSheetHeight: sheetExpanded ? Math.min(maximumHeight,Math.max(minimumSheetHeight,naturalSheetHeight))
        : Math.min(Math.max(collapsedHeight,minimumSheetHeight),Math.max(minimumSheetHeight,naturalSheetHeight))
    height: visible ? Math.min(maximumHeight,Math.max(minimumSheetHeight,targetSheetHeight+handle.travel)) : 0
    clip: true

    function fmt(epoch) { return epoch > 0 ? Qt.formatDateTime(new Date(epoch), "hh:mm") : "" }
    function validPoint(p) { return Progress.validPoint(p) }
    function distance(a,b) { return Progress.distance(a,b) }
    function stopName(stop) { return stop && stop.name ? stop.name : "Selected location" }
    function timing(j) { return j.networkOnly ? "offline · excludes waiting" : fmt(j.departureEpoch) + " – " + fmt(j.arrivalEpoch) }
    function updateClock() { now = Date.now() }
    function openComparison(values, points, mode, epoch) {
        searchMode = mode === undefined ? 0 : mode
        searchEpoch = epoch === undefined ? 0 : epoch
        lastReplanAttempt=0
        updateClock()
        manualStart = false
        proposedRoutes=[];proposedEndpoints=[];refreshChangedRoute=false
        routes = values
        endpoints = points
        selected = 0
        info = ""
        comparing = values.length > 0
        guiding = false
        expanded = false
        sheetExpanded = false
        body.contentY = 0
        offlineConfirmed = false
        offlineStartLeg = journey && journey.offline ? Math.max(0,Math.min(journey.legs.length-1,journey.resumeLeg||0)) : 0
        keepOfflineProgress = false
        refreshBlocked = false
        automaticRequest = false
        legIndex = 0
        routeOverlayChanged()
        fitRequested()
    }
    function pick(index) {
        if (!comparing || index < 0 || index >= routes.length) return
        selected = index
        info = ""
        fitRequested()
    }
    function finishNativeWalk() {
        walkFollowing = false
        walkFinishTimer.stop()
        walkStarted = false
        if (mapItem.routing.navigating) mapItem.routing.stopNavigation()
        else if (mapItem.routing.active) mapItem.routing.close()
        walkStarted = false
    }
    function stop() {
        if (guiding) { mapItem.routing.cancelGuidance(); finishNativeWalk() }
        refreshing = false
        automaticRequest = false
        refreshBlocked = false
        replanning = false
        automaticReplan = false
        proposedRoutes=[];proposedEndpoints=[];refreshChangedRoute=false
        keepOfflineProgress = false
        if (planner.busy) planner.cancel()
        guiding = false
        comparing = false
        expanded = false
        sheetExpanded = false
        routes = []
        info = ""
        routeOverlayChanged()
        stopped()
    }
    function requestStart() {
        updateClock()
        mapItem.requestSailNavLocation()
        if (journey && journey.networkOnly && readyToStart) {
            if (freshFix && distance(mapItem.transitPosition, endpoints[0]) <= 350 && !journey.resumeLeg) { start(false); return }
            pageStack.push(Qt.resolvedUrl("MessageDialog.qml"), {
                title: "Follow offline itinerary?",
                message: "Check your starting point and service times.",
                acceptAction: function() { if (panel.comparing && panel.journey && panel.journey.networkOnly) panel.start(true) }
            }); return
        }
        if (readyToStart) { start(false); return }
        if (!journey || !journey.legs.length || journey.offline || connectionWarning || journey.arrivalEpoch <= now || journey.departureEpoch < now-5*60000) return
        pageStack.push(Qt.resolvedUrl("MessageDialog.qml"), {
            title: "Location not ready",
            acceptText: "Follow manually",
            message: (!freshFix ? locationStatus() + " " : "") +
                "Check your starting point and departure times.",
            acceptAction: function() { if (panel.comparing && panel.journey && !panel.connectionWarning) panel.start(true) }
        })
    }
    function start(manual) {
        updateClock()
        if (!readyToStart && (!manual || !journey || journey.offline || connectionWarning || journey.arrivalEpoch<=now || journey.departureEpoch<now-5*60000)) return
        manualStart = !!manual
        comparing = false
        guiding = true
        expanded = false
        sheetExpanded = false
        body.contentY = 0
        legIndex = journey.offline ? offlineStartLeg : 0
        keepOfflineProgress = !!journey.offline && !journey.networkOnly
        beginLeg()
        fitRequested()
    }
    function walkTarget() {
        if (!leg) return null
        if (validPoint(leg.to)) return leg.to
        if (leg.geometry && leg.geometry.length > 1) return leg.geometry[leg.geometry.length - 1]
        return null
    }
    function startWalk() {
        var target = walkTarget()
        if (journey && journey.accessibilityRequested) {
            info = "Use the provider's walking details and station signs. Native walking routes are not guaranteed to be step-free."
            return
        }
        mapItem.requestSailNavLocation()
        if (!freshFix || !target) { info = !target ? "No mapped walking destination. Use the itinerary." : locationStatus(); return }
        manualStart = false
        if (distance(mapItem.transitPosition, target) < 25) {
            info = "You appear to be at the walking destination. Confirm when you have arrived."
            return
        }
        walkAttempted = true
        walkStarted = mapItem.routing.startTransitWalk(target.lat, target.lon, stopName(leg.to))
        info = walkStarted ? "" : appInfo.localized("cmf_walk_unavailable")
    }
    function beginLeg() {
        boarded = false
        passedStops = 0
        stopEvidence = ({passed:0,count:0,last:0})
        warned = false
        missedAlerted = false
        walkAttempted = false
        walkStarted = false
        walkFollowing = false
        info = ""
        if (!leg) return
        if (leg.walk) {
            mapItem.routing.speakTransit(mapItem.routing.voiceText("cmf_ui_walk_to", [stopName(leg.to)]))
            if (!manualStart) startWalk()
            else info = appInfo.localized("cmf_ui_83")
        } else {
            mapItem.routing.speakTransit(mapItem.routing.voiceText("cmf_ui_board_at",[leg.line,stopName(leg.from)]) + (leg.headsign ? ". " + mapItem.routing.voiceText("cmf_ui_towards",[leg.headsign]) : "") + (leg.from.platform ? ". " + mapItem.routing.voiceText("cmf_ui_platform",[leg.from.platform]) : ""))
        }
    }
    function advance() {
        if (!guiding || !leg) return
        if (leg.walk) finishNativeWalk()
        if (legIndex + 1 >= journey.legs.length) {
            stop()
            mapItem.routing.speakTransit(mapItem.routing.voiceText("cmf_ui_journey_ended",[]))
            return
        }
        legIndex++
        proposedRoutes=[];proposedEndpoints=[];refreshChangedRoute=false
        manualStart = false
        beginLeg()
        checkpoint()
    }
    function board() {
        if (!guiding || boarded) return
        if (!leg || leg.walk || (leg.cancelled && !(journey.offline && offlineConfirmed))) return
        boarded = true
        proposedRoutes=[];proposedEndpoints=[]
        info = ""
        mapItem.routing.speakTransit(mapItem.routing.voiceText("cmf_ui_alight_at",[stopName(leg.to)]))
    }
    function updateProgress() {
        updateClock()
        if (!guiding || !leg) return
        // Refresh the proposed replacement only after it becomes invalid. Never interrupt a ride.
        if (proposedRoutes.length && (boarded || !Reopt.validCandidate(proposedRoutes[0],proposedEndpoints[0],proposedEndpoints[1],now))) {
            proposedRoutes=[];proposedEndpoints=[]
        }
        var missed=!leg.walk&&!boarded&&!journey.networkOnly&&(leg.cancelled||now>leg.departureEpoch+120000)
        if (Qt.application.active && !proposedRoutes.length && (connectionWarning||missed||refreshChangedRoute) &&
            Reopt.eligible(journey,legIndex,boarded,mapItem.transitPosition,now,lastReplanAttempt,planner.busy||replanning||refreshing,planner.liveJourneyUpdates)) {
            replan(true)
        }
        if (leg.walk) {
            if (walkConnectionWarning && !missedAlerted) {
                missedAlerted = true
                info = appInfo.localized("cmf_connection_changed")
                mapItem.routing.speakTransit(mapItem.routing.voiceText("cmf_connection_changed",[]))
            }
            // Resume walking guidance when a usable fix arrives after entering a walking leg.
            if (!manualStart && !walkAttempted && !walkStarted && !walkFollowing && freshFix && walkTarget() && distance(mapItem.transitPosition, walkTarget()) >= 25 && !journey.accessibilityRequested && !mapItem.routing.building && !mapItem.routing.navigating) startWalk()
            return
        }
        if (!boarded) {
            if (!missedAlerted && !journey.offline && (leg.cancelled || now > leg.departureEpoch + 120000)) {
                missedAlerted = true
                info = appInfo.localized("cmf_connection_changed")
                mapItem.routing.speakTransit(mapItem.routing.voiceText("cmf_connection_changed",[]))
            }
            return
        }
        // Never infer boarding or alighting from a timer or GPS alone. A close, accurate fix can
        // confirm progress near a stop; an estimate remains explicitly labelled when fixes are absent.
        var stops = leg.stops || []
        var evidence = Progress.stopProgress(stops, passedStops, stopEvidence, mapItem.transitPosition, now)
        stopEvidence = evidence
        if (evidence.passed > passedStops) passedStops = evidence.passed
        var nearby = Progress.freshFix(mapItem.transitPosition, now, 45) && passedStops >= stops.length && validPoint(leg.to) && distance(mapItem.transitPosition, leg.to) < 180
        var estimate = journey.offline || (leg.realTime && stale) ? Progress.scheduleTime(leg.to) : leg.arrivalEpoch
        var timed = estimate > 0 && estimate-now <= 90000 && estimate-now > -180000
        if (!warned && (nearby || timed)) {
            warned = true
            info = (nearby ? "Approaching " : "Estimated arrival soon at ") + stopName(leg.to) + ". Check stop signs."
            mapItem.routing.speakTransit(mapItem.routing.voiceText("cmf_ui_alight_at",[stopName(leg.to)]))
        }
    }
    function confirmNextStop() {
        if (!guiding || !boarded || !leg || leg.walk) return
        var stops=leg.stops||[]
        if (passedStops < stops.length) { passedStops++; stopEvidence=({passed:passedStops,count:0,last:0}) }
    }
    function nextStopLabel() {
        if (!leg || leg.walk || !boarded) return ""
        var stops = leg.stops || []
        if (passedStops > 0 && passedStops >= stops.length)
            return "Next listed stop: " + stopName(leg.to) + " - confirm alighting"
        if (passedStops > 0 && freshFix)
            return "Next listed stop: " + stopName(stops[passedStops]) + " (GPS-assisted or confirmed)"
        if (journey.networkOnly) return "Next listed stop: " + stopName(passedStops < stops.length ? stops[passedStops] : leg.to) + " — confirm from signs"
        if (journey.offline || (leg.realTime && stale)) {
            var scheduled = Progress.nextScheduledStop(leg, passedStops, now)
            return scheduled ? "Scheduled next stop: " + stopName(scheduled) + " (not live)" : "Check station signs for " + stopName(leg.to) + " - times unavailable or stale"
        }
        for (var i = passedStops; i < stops.length; ++i)
            if ((stops[i].arrivalEpoch || stops[i].departureEpoch || 0) > now)
                return "Estimated next stop: " + stopName(stops[i])
        return "Alight at " + stopName(leg.to) + " - check onboard announcements"
    }
    function refresh(automatic) {
        if (!journey || planner.busy || journey.provider !== "Transitous" || journey.offline || journey.scheduledOnly || !journey.id) return
        refreshing = true
        automaticRequest = !!automatic
        if (!automatic) info = ""
        planner.refresh(journey.id)
    }
    function sameStop(a,b) { return Progress.sameStop(a,b) }
    function sameJourney(old, updated) {
        if (!old || !updated || !updated.legs || old.legs.length !== updated.legs.length) return false
        for (var i = 0; i < old.legs.length; ++i) {
            var a = old.legs[i], b = updated.legs[i]
            if (a.walk !== b.walk) return false
            if (!a.walk && (a.line !== b.line || !sameStop(a.from,b.from) || !sameStop(a.to,b.to) ||
                             ((a.tripId || b.tripId) && a.tripId !== b.tripId))) return false
            if (a.walk && (!sameStop(a.from,b.from) || !sameStop(a.to,b.to))) return false
            if (guiding && boarded && i === legIndex) {
                var before=a.stops||[], after=b.stops||[]
                if (before.length !== after.length) return false
                for(var j=0;j<before.length;j++) if (!sameStop(before[j],after[j])) return false
            }
        }
        return true
    }
    NetworkFallback { id: networkSearch; planner: panel.planner }
    function acceptReplacement() {
        updateClock()
        if(!guiding||!proposedRoutes.length||!Reopt.canAccept(proposedRoutes[0],proposedEndpoints[0],proposedEndpoints[1],mapItem.transitPosition,now,boarded)) {
            proposedRoutes=[];proposedEndpoints=[];info=appInfo.localized("cmf_replan_expired");return
        }
        var next=proposedRoutes.slice(), points=proposedEndpoints.slice(), saveProgress=keepOfflineProgress
        finishNativeWalk();routes=next;endpoints=points;selected=0;legIndex=0;manualStart=false
        proposedRoutes=[];proposedEndpoints=[];refreshChangedRoute=false;refreshBlocked=false
        keepOfflineProgress=saveProgress
        beginLeg();routeOverlayChanged();fitRequested();checkpoint()
    }
    function replan(automatic) {
        updateClock()
        if (!freshFix || mapItem.transitPosition.simulated || planner.busy || replanning || refreshing || endpoints.length !== 2 || (guiding && boarded)) return
        automaticReplan=!!automatic
        lastReplanAttempt=now
        proposedRoutes=[];proposedEndpoints=[]
        replanning = true
        info = appInfo.localized("cmf_replanning")
        replanEndpoints = [{lat:mapItem.transitPosition.lat, lon:mapItem.transitPosition.lon, name:appInfo.localized("core_my_position")}, endpoints[1]]
        if (journey && journey.localTimetable) {
            var result
            try { result=Local.plan(planner.readLocalPack(journey.localPack),replanEndpoints,Date.now(),planner.preferences) }
            catch(e) { result={routes:[],error:appInfo.localized("cmf_no_replacement")} }
            if(result.routes.length) {planner.setLocalResults(result.routes,"");return}
        }
        if (planner.requestOfflineNetwork()) return
        if (journey && journey.networkOnly) {
            var provider=planner.preferredProvider
            if(provider==="HERE")planner.requestHere(replanEndpoints,0,"","")
            else planner.request(replanEndpoints,0,"")
            return
        }
        if (journey && journey.offline) {
            // Requery the selected service when connected rather than interrupting guidance.
            if(planner.preferredProvider==="HERE")planner.requestHere(replanEndpoints,0,"","")
            else planner.request(replanEndpoints,0,"")
        } else if (journey && journey.provider === "HERE") planner.requestHere(replanEndpoints, 0, "", "")
        else planner.request(replanEndpoints, 0, "")
    }
    Connections {
        target: panel.planner
        onChanged: {
            if (panel.replanning && panel.planner.networkFallback) { networkSearch.begin(panel.replanEndpoints); return }
            if (panel.planner.busy) return
            if (panel.refreshing) {
                panel.refreshing = false
                panel.automaticRequest = false
                if (panel.planner.error !== "") { panel.refreshBlocked = true; panel.info = panel.planner.error + " • Keeping last known journey." }
                else if (panel.sameJourney(panel.journey, panel.planner.refreshed)) {
                    var values = panel.routes.slice(0)
                    var updated = JSON.parse(JSON.stringify(panel.planner.refreshed))
                    updated.accessibilityRequested = panel.journey.accessibilityRequested || false
                    updated.scheduledOnly = panel.journey.scheduledOnly || false
                    values[panel.selected] = updated
                    panel.routes = values
                    panel.routeOverlayChanged()
                    panel.refreshBlocked = false
                    panel.info = panel.connectionWarning ? appInfo.localized("cmf_connection_changed") : ""
                    panel.checkpoint()
                } else { panel.refreshBlocked = true; panel.refreshChangedRoute=true; panel.info=appInfo.localized("cmf_connection_changed") }
            } else if (panel.replanning) {
                panel.replanning = false
                panel.automaticReplan=false
                var candidates=panel.planner.itineraries.filter(function(j){return Reopt.validCandidate(j,panel.replanEndpoints[0],panel.replanEndpoints[1],Date.now())})
                if (panel.planner.error !== "" || candidates.length === 0) {
                    panel.info=appInfo.localized("cmf_no_replacement")
                } else if (panel.guiding) {
                    if(!panel.boarded) {
                        panel.proposedEndpoints=panel.replanEndpoints.slice()
                        panel.proposedRoutes=candidates
                        panel.info=appInfo.localized("cmf_replacement_available")
                    }
                } else {
                    panel.openComparison(candidates,panel.replanEndpoints)
                }
            }
        }
    }
    Connections {
        target: panel.mapItem.routing
        onNavigationChanged: {
            if (!panel.guiding || !panel.leg || !panel.leg.walk) return
            if (panel.mapItem.routing.navigating) {
                panel.walkFollowing = true
                panel.info = ""
            } else if (panel.walkFollowing) {
                panel.info = "Walking guidance ended. Confirm when you have reached the destination."
            }
        }
        onRouteArrived: {
            if (panel.guiding && panel.leg && panel.leg.walk && panel.walkFollowing) walkFinishTimer.restart()
        }
        onStateChanged: {
            if (panel.guiding && panel.leg && panel.leg.walk && panel.walkStarted && !panel.mapItem.routing.building && !panel.mapItem.routing.built && panel.mapItem.routing.errorMessage !== "")
                panel.info = "Walking route unavailable: " + panel.mapItem.routing.errorMessage + " Download the required maps or retry."
        }
    }
    Timer { interval: 1000; repeat: true; running: panel.visible && (panel.guiding || Qt.application.active); onTriggered: panel.updateProgress() }
    Timer {
        interval: 120000; repeat: true
        running: panel.guiding && !!panel.journey && panel.journey.provider === "Transitous" && !panel.journey.offline && !panel.journey.scheduledOnly && !!panel.journey.id && panel.planner.liveJourneyUpdates && Qt.application.active && !panel.refreshBlocked && !panel.replanning
        onTriggered: if (!panel.planner.busy) panel.refresh(true)
    }
    Timer {
        id: walkFinishTimer
        interval: 1200
        onTriggered: {
            panel.updateClock()
            if (panel.guiding && panel.leg && panel.leg.walk && panel.walkFollowing && !panel.mapItem.routing.navigating &&
                Progress.freshFix(panel.mapItem.transitPosition, panel.now, 30) && panel.distance(panel.mapItem.transitPosition, panel.walkTarget()) <= 30)
                panel.advance()
        }
    }

    radius: Theme.paddingMedium
    Column {
        id: header
        width: parent.width
        spacing: Theme.paddingSmall/2
        SheetHandle { id:handle; width:parent.width; available:panel.comparing||panel.guiding; expanded:panel.sheetExpanded; onResizeRequested:panel.toggleSheet(expanded) }
        Row {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            height: Math.max(Theme.itemSizeSmall, panel.guiding ? overviewButton.height : 0)
            spacing: Theme.paddingSmall
            Label {
                width: Math.max(0, parent.width - (panel.guiding
                       ? overviewButton.width + (headerVoice.visible ? headerVoice.width + parent.spacing : 0)
                       : closeButton.width + shareButton.width + timeButton.width + preferencesButton.width + 3 * parent.spacing)
                       - parent.spacing)
                anchors.verticalCenter: parent.verticalCenter
                text: panel.guiding && panel.journey ? "Leg " + (panel.legIndex + 1) + "/" + panel.journey.legs.length + (panel.journey.networkOnly ? " · Offline network" : " · Arrive " + panel.fmt(panel.journey.arrivalEpoch))
                      : appInfo.localized("cmf_ui_journeys_count",[String(panel.routes.length)])
                font.weight: Font.DemiBold
                color: SailNavStyle.ink(panel.dark)
                font.pixelSize: SailNavStyle.detailSize()
                truncationMode: TruncationMode.Fade
            }
            SailNavAction { primary:false;
                id: overviewButton
                width: Math.min(implicitWidth, parent.width * 0.32)
                compact: true
                anchors.verticalCenter: parent.verticalCenter
                visible: panel.guiding
                symbol: panel.sheetExpanded ? "⌄" : "⌃"
                text: appInfo.localized("cmf_ui_25")
                onClicked: panel.toggleSheet(!panel.sheetExpanded)
            }
            NavigationVoiceButton {
                id: headerVoice
                size: Theme.itemSizeSmall
                flat: true
                visible: appInfo.voiceSupported && panel.guiding && panel.showVoiceControl
                routing: panel.mapItem ? panel.mapItem.routing : null
                onSettingsRequested: panel.voiceRequested()
            }
            MapButton { id:timeButton; size:Theme.itemSizeSmall; flat:true; visible:panel.comparing; source:Qt.resolvedUrl("cmf-icons/clock.svg"); description:appInfo.localized("cmf_ui_26"); enabled:!panel.planner.busy; onClicked:panel.scheduleRequested(panel.endpoints) }
            MapButton { id:preferencesButton; size:Theme.itemSizeSmall; flat:true; visible:panel.comparing; source:Qt.resolvedUrl("cmf-icons/options.svg"); description:appInfo.localized("cmf_ui_5"); enabled:!panel.planner.busy; onClicked:panel.preferencesRequested() }
            MapButton { id:shareButton; size:Theme.itemSizeSmall; flat:true; visible:panel.comparing; source:Qt.resolvedUrl("cmf-icons/share.svg"); description:appInfo.localized("cmf_ui_51"); onClicked:panel.shareRequested() }
            MapButton {
                id: closeButton
                size:Theme.itemSizeSmall
                flat: true
                anchors.verticalCenter: parent.verticalCenter
                source:Qt.resolvedUrl("cmf-icons/close.svg")
                description:appInfo.localized("cmf_ui_88")
                visible: !panel.guiding
                onClicked: panel.stop()
            }
        }
        Label {
            x:Theme.horizontalPageMargin; width:parent.width-2*x
            visible:panel.comparing && !!panel.journey && !!panel.journey.networkOnly
            text:appInfo.localized("cmf_ui_24"); font.pixelSize:SailNavStyle.detailSize(); color:SailNavStyle.muted(panel.dark)
        }
    }
    SilicaFlickable {
        id: body
        anchors.top: header.bottom
        anchors.bottom: footer.top
        width: parent.width
        contentHeight: bodyColumn.height
        clip: true
        boundsBehavior:Flickable.DragOverBounds
        property real startY:0
        property real furthestY:0
        onMovementStarted:{startY=contentY;furthestY=contentY}
        onContentYChanged:if(dragging){if(Math.abs(contentY-startY)>Math.abs(furthestY-startY))furthestY=contentY}
        onMovementEnded:{if(panel.comparing||panel.guiding){var dy=furthestY-startY;if(!panel.sheetExpanded&&dy>Theme.paddingMedium)panel.toggleSheet(true);else if(panel.sheetExpanded&&startY<=Theme.paddingSmall&&dy < -Theme.paddingMedium)panel.toggleSheet(false)}}
        Column {
            id: bodyColumn
            width: parent.width
            spacing: Theme.paddingSmall
            Column {
                id: choices
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: panel.comparing
                spacing: Theme.paddingSmall
                Repeater {
                    model: panel.shownRoutes
                    RouteChoiceCard {
                        id:journeyCard
                        property int routeIndex:modelData
                        property var itinerary:panel.routes[routeIndex]||({legs:[],minutes:0,walkMinutes:0,transfers:0})
                        width:choices.width
                        selected:panel.selected===routeIndex
                        headline:(itinerary.networkOnly?"≈ ":"")+appInfo.localized("cmf_ui_minutes",[String(itinerary.minutes)])
                        timing:panel.timing(itinerary)
                        subtitle:appInfo.localized("cmf_ui_walking_minutes",[String(itinerary.walkMinutes)])+" · "+appInfo.localized("cmf_ui_transfers",[String(itinerary.transfers)])
                        badges:Summary.badges(itinerary,function(k,args){return appInfo.localized(k,args||[])})
                        onChosen:panel.pick(routeIndex)
                    }
                }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: panel.comparing && !!panel.journey && !panel.readyToStart && (panel.sheetExpanded || !!panel.connectionWarning || !panel.freshFix)
                text: panel.journey.offline ? "Confirm your departure."
                      : panel.connectionWarning !== "" ? "Choose another journey or replan."
                      : !panel.freshFix ? panel.locationStatus()
                      : panel.journey.departureEpoch - panel.now >= 30*60000 ? appInfo.localized("cmf_ui_82")
                      : panel.journey.arrivalEpoch <= panel.now || panel.journey.departureEpoch <= panel.now - 5*60000 ? "Departure passed. Replan."
                      : "Start near the origin or replan."
                color: SailNavStyle.muted(Theme.colorScheme === Theme.LightOnDark)
                font.pixelSize: SailNavStyle.detailSize()
                wrapMode: Text.Wrap
            }
            SailNavAction { x:Theme.horizontalPageMargin; width:parent.width-2*x; primary:false; visible:panel.comparing&&panel.sheetExpanded; text:appInfo.localized("cmf_ui_92"); onClicked:panel.timelineRequested() }
            SailNavAction { x:Theme.horizontalPageMargin; width:parent.width-2*x; primary:false; visible:panel.comparing&&panel.sheetExpanded&&panel.showOtherService; enabled:!panel.planner.busy; text:panel.journey&&panel.journey.provider==="HERE"?"Use Transitous":"Use HERE"; onClicked:panel.otherServiceRequested(panel.journey.provider==="HERE"?"Transitous":"HERE") }
            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: panel.guiding && !!panel.leg
                spacing: Theme.paddingSmall
                Label {
                    width: parent.width
                    text: !panel.leg ? "" : panel.leg.walk ? appInfo.localized("cmf_ui_walk_to",[panel.stopName(panel.leg.to)])
                          : panel.boarded ? appInfo.localized("cmf_ui_alight_at",[panel.stopName(panel.leg.to)])
                          : appInfo.localized("cmf_ui_board_at",[String(panel.leg.line||panel.leg.mode||""),panel.stopName(panel.leg.from)])
                    textFormat: Text.PlainText
                    font.bold: true
                    font.pixelSize: SailNavStyle.bodySize()
                    wrapMode: Text.Wrap
                }
                Label {
                    width: parent.width
                    visible: !!panel.leg && !!text
                    text: panel.leg ? [panel.legDuration(panel.leg),!panel.leg.walk && !panel.boarded && panel.leg.from.platform ? appInfo.localized("cmf_ui_platform",[String(panel.leg.from.platform)]) : "",!panel.leg.walk && panel.leg.headsign ? appInfo.localized("cmf_ui_towards",[panel.leg.headsign]) : ""].filter(function(x){return !!x}).join(" · ") : ""
                    textFormat: Text.PlainText
                    color: SailNavStyle.muted(panel.dark)
                    font.pixelSize: SailNavStyle.detailSize()
                    wrapMode: Text.Wrap
                }
                Label {
                    width: parent.width
                    visible: panel.sheetExpanded && !!panel.leg && !panel.leg.walk && !!text
                    text: panel.leg && !panel.journey.networkOnly ? panel.fmt(panel.leg.departureEpoch) + " – " + panel.fmt(panel.leg.arrivalEpoch) : ""
                    textFormat: Text.PlainText
                    font.pixelSize: SailNavStyle.detailSize()
                    wrapMode: Text.Wrap
                }
                Label { width: parent.width; visible: !!panel.leg && !!panel.leg.incidents; text: panel.leg && panel.leg.incidents ? "Provider incident: " + panel.leg.incidents : ""; textFormat: Text.PlainText; wrapMode: Text.Wrap; color: Theme.errorColor; font.pixelSize: SailNavStyle.detailSize() }
                Label {
                    width: parent.width
                    visible: !!panel.leg && !!panel.nextStopLabel()
                    text: panel.nextStopLabel()
                    textFormat: Text.PlainText
                    color: SailNavStyle.accent(panel.dark)
                    font.pixelSize: SailNavStyle.detailSize()
                    wrapMode: Text.Wrap
                }
                Label {
                    width: parent.width
                    visible: !!panel.leg && !!panel.journey && !panel.journey.offline && !panel.leg.walk && !panel.boarded && panel.now > panel.leg.departureEpoch + 60000
                    text: "Planned departure has passed. Refresh or replan; do not assume the service is waiting."
                    font.pixelSize: SailNavStyle.detailSize()
                    color: Theme.errorColor
                    wrapMode: Text.Wrap
                }
                Label {
                    width: parent.width
                    visible: !!panel.leg && panel.leg.cancelled
                    text: panel.journey && panel.journey.offline ? "Service was reported cancelled when saved. Confirm current conditions." : "Service cancelled according to the provider. Replan."
                    font.pixelSize: SailNavStyle.detailSize()
                    color: Theme.errorColor
                    wrapMode: Text.Wrap
                }
                Label {
                    width: parent.width
                    visible: !panel.freshFix || !!panel.mapItem.transitPosition.simulated
                    text: panel.locationStatus()
                    font.pixelSize: SailNavStyle.detailSize()
                    color: SailNavStyle.muted(Theme.colorScheme === Theme.LightOnDark)
                    wrapMode: Text.Wrap
                }
            }
            Label {
                x: Theme.horizontalPageMargin; width: parent.width-2*x
                visible: panel.guiding && panel.sheetExpanded && !!panel.journey
                text: panel.journey ? (panel.journey.networkOnly ? appInfo.localized("cmf_ui_24") : panel.journey.offline ? "Saved journey · check departure times" : panel.journey.localTimetable ? "Local timetable • no live updates" : (panel.journey.provider === "HERE" || panel.journey.provider === "TfL" || panel.journey.provider === "TMB") ? "Timing freshness unconfirmed" : panel.leg && !panel.leg.realTime ? "Scheduled times • check service signs" : panel.stale ? "Times may be stale • refresh or use station signs" : "Updated " + panel.fmt(panel.journey.updatedEpoch)) : ""
                wrapMode: Text.Wrap; font.pixelSize: SailNavStyle.detailSize(); color: SailNavStyle.muted(Theme.colorScheme === Theme.LightOnDark)
            }
            Column {
                x:Theme.horizontalPageMargin;width:parent.width-2*x;spacing:Theme.paddingSmall
                visible:panel.guiding && panel.sheetExpanded && !panel.boarded && panel.proposedRoutes.length>0
                Label {width:parent.width;wrapMode:Text.Wrap;color:SailNavStyle.ink(panel.dark);text:panel.proposedRoutes.length?appInfo.localized("cmf_replacement_available")+" · "+appInfo.localized("cmf_ui_minutes",[String(panel.proposedRoutes[0].minutes)]):"";font.pixelSize:SailNavStyle.detailSize()}
                Label {width:parent.width;visible:panel.proposedRoutes.length>0;text:panel.proposedRoutes.length?panel.timing(panel.proposedRoutes[0])+" · "+(panel.proposedRoutes[0].lines||""):"";wrapMode:Text.Wrap;textFormat:Text.PlainText;color:SailNavStyle.muted(panel.dark);font.pixelSize:SailNavStyle.detailSize()}
                Row {width:parent.width;spacing:Theme.paddingSmall
                    SailNavAction {width:(parent.width-parent.spacing)/2;text:appInfo.localized("cmf_accept_replacement");onClicked:panel.acceptReplacement()}
                    SailNavAction {width:(parent.width-parent.spacing)/2;primary:false;text:appInfo.localized("cmf_keep_journey");onClicked:{panel.proposedRoutes=[];panel.proposedEndpoints=[];panel.info="";panel.lastReplanAttempt=Date.now()}}
                }
            }
            Row {
                x:Theme.horizontalPageMargin;width:parent.width-2*x;spacing:Theme.paddingSmall
                visible:panel.guiding && panel.sheetExpanded && !!panel.leg
            SailNavAction { primary:false; width: (parent.width-parent.spacing)/2; text: panel.leg && panel.leg.walk ? (!panel.freshFix ? appInfo.localized("cmf_ui_80") : appInfo.localized("cmf_ui_retry_walk")) : appInfo.localized("cmf_ui_81"); enabled: !!panel.leg && (panel.freshFix || panel.leg.walk) && !panel.planner.busy && (panel.leg.walk ? !panel.mapItem.routing.navigating && !panel.mapItem.routing.building : !panel.boarded); onClicked: panel.leg.walk ? (panel.freshFix ? panel.startWalk() : panel.mapItem.requestSailNavLocation()) : panel.replan() }
            SailNavAction { primary:false; width: (parent.width-parent.spacing)/2; text: panel.mapItem.routing.voiceAvailable ? appInfo.localized("pref_tts_voice_title") : appInfo.localized("cmf_ui_66"); onClicked: panel.voiceRequested() }
            }
            Row {
                x:Theme.horizontalPageMargin;width:parent.width-2*x;spacing:Theme.paddingSmall
                visible:panel.guiding && panel.sheetExpanded
                SailNavAction { primary:false; width:(parent.width-parent.spacing)/2; text:appInfo.localized("cmf_ui_92"); onClicked:panel.timelineRequested() }
                SailNavAction {
                    primary:false; width:(parent.width-parent.spacing)/2
                    property bool canRefresh:panel.journey && panel.journey.provider==="Transitous" && !!panel.journey.id && !panel.journey.offline && !panel.journey.scheduledOnly
                    visible:canRefresh || (!!panel.leg && panel.leg.walk && !panel.boarded)
                    text:canRefresh ? appInfo.localized("cmf_ui_refresh_times") : appInfo.localized("cmf_ui_81")
                    enabled:!panel.planner.busy && (canRefresh || (panel.freshFix && !panel.boarded))
                    onClicked:canRefresh ? panel.refresh(false) : panel.replan()
                }
            }
            Label {
                x: Theme.horizontalPageMargin; width: parent.width-2*x
                visible: !!panel.journey && !!panel.journey.localTimetable && panel.comparing && panel.sheetExpanded
                text: "Offline timetable · walking times estimated."
                color: SailNavStyle.muted(Theme.colorScheme === Theme.LightOnDark); wrapMode: Text.Wrap; font.pixelSize: SailNavStyle.detailSize()
            }
            Label {
                x: Theme.horizontalPageMargin; width: parent.width-2*x
                visible: (panel.guiding || panel.comparing) && panel.connectionWarning !== ""
                text: appInfo.localized("cmf_connection_changed"); color: Theme.errorColor; wrapMode: Text.Wrap; textFormat: Text.PlainText
            }
            SailNavAction { primary:false;
                anchors.horizontalCenter: parent.horizontalCenter
                visible: panel.guiding && panel.sheetExpanded && !panel.boarded && !!panel.leg && panel.leg.walk && !!panel.journey && panel.journey.provider==="Transitous" && !!panel.journey.id && !panel.journey.offline && !panel.journey.scheduledOnly
                enabled: panel.freshFix && !panel.planner.busy
                width: parent.width-2*Theme.horizontalPageMargin
                text: appInfo.localized("cmf_ui_81")
                onClicked: panel.replan()
            }
            SailNavAction { primary:false;
                anchors.horizontalCenter: parent.horizontalCenter
                visible: panel.guiding && panel.sheetExpanded && panel.boarded && !!panel.leg && !panel.leg.walk && panel.passedStops < (panel.leg.stops||[]).length
                width: parent.width-2*Theme.horizontalPageMargin
                text: "Confirm next stop passed"
                onClicked: panel.confirmNextStop()
            }
            Label {
                x: Theme.horizontalPageMargin; width: parent.width-2*x
                visible: panel.guiding && panel.sheetExpanded && panel.keepOfflineProgress
                text: "Offline progress saved after each leg. Resume requires confirmation."
                color: SailNavStyle.muted(Theme.colorScheme === Theme.LightOnDark); font.pixelSize: SailNavStyle.detailSize(); wrapMode: Text.Wrap
            }
            TextSwitch {
                width: parent.width; visible: panel.comparing && !!panel.journey && !!panel.journey.offline && !panel.journey.networkOnly
                text: "Follow saved route offline"
                description: "Times may have expired. Confirm you are at the selected leg and check actual departures, boarding and alighting. No new timetable is calculated. Walking guidance needs a location update."
                checked: panel.offlineConfirmed; onCheckedChanged: panel.offlineConfirmed = checked
            }
            ComboBox {
                width: parent.width; visible: panel.comparing && !!panel.journey && !!panel.journey.offline && (!panel.journey.networkOnly || !!panel.journey.resumeLeg)
                label: "Start or resume at leg"
                currentIndex: panel.offlineStartLeg
                onCurrentIndexChanged: if (currentIndex >= 0) panel.offlineStartLeg = currentIndex
                menu: ContextMenu {
                    Repeater {
                        model: panel.journey && panel.journey.offline ? panel.journey.legs : []
                        MenuItem { text: (index+1) + ". " + (modelData.walk ? appInfo.localized("cmf_ui_walk_to",[panel.stopName(modelData.to)]) : modelData.line + " from " + panel.stopName(modelData.from)) }
                    }
                }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: !!panel.info && panel.info!==panel.locationStatus() && panel.info!==appInfo.localized("cmf_ui_83") && (!panel.guiding || panel.sheetExpanded || panel.freshFix)
                text: panel.info
                textFormat: Text.PlainText
                color: SailNavStyle.accent(panel.dark)
                font.pixelSize: SailNavStyle.detailSize()
                wrapMode: Text.Wrap
            }
            Row {
                x: Theme.horizontalPageMargin; width: parent.width-2*x; spacing: Theme.paddingSmall
                visible: !!panel.journey && panel.sheetExpanded
                SailNavAction { primary:false; width: parent.width; compact:true; symbol:"↓"; text: panel.guiding ? "Save progress" : appInfo.localized("cmf_ui_87"); enabled: panel.journey && (panel.journey.provider === "Transitous" || panel.journey.localTimetable || panel.journey.networkOnly); onClicked: panel.saveOffline() }
            }
            Column {
                x: Theme.horizontalPageMargin; width: parent.width-2*x
                visible: panel.guiding && panel.sheetExpanded && !!panel.journey; spacing: Theme.paddingSmall
                Repeater {
                    model: panel.guiding && panel.sheetExpanded && panel.journey ? panel.journey.legs.slice(panel.legIndex) : []
                    Item {
                        width: parent.width; height: summary.height + Theme.paddingSmall
                        Rectangle { anchors.left:parent.left; width:Math.max(2,Theme.paddingSmall/4); height:parent.height; radius:width/2; color:modelData.walk?Theme.secondaryColor:(modelData.color||Theme.highlightColor) }
                        Column {
                            id:summary
                            x:Theme.paddingMedium; y:Theme.paddingSmall/2; width:parent.width-2*x; spacing:Theme.paddingSmall/3
                            property var legSummary:Summary.compact(modelData,function(k,args){return appInfo.localized(k,args||[])})
                            Label { width:parent.width; text:summary.legSummary.title; textFormat:Text.PlainText; wrapMode:Text.Wrap; font.bold:!modelData.walk; font.pixelSize:SailNavStyle.detailSize(); color:SailNavStyle.ink(Theme.colorScheme===Theme.LightOnDark) }
                            Label { width:parent.width; visible:!!text; text:summary.legSummary.detail; textFormat:Text.PlainText; wrapMode:Text.Wrap; font.pixelSize:SailNavStyle.detailSize(); color:Theme.primaryColor }
                            Label { width:parent.width; visible:!!text; text:summary.legSummary.stats; textFormat:Text.PlainText; wrapMode:Text.Wrap; font.pixelSize:SailNavStyle.detailSize(); color:Theme.secondaryColor }
                        }
                    }
                }
                Row { width:parent.width; spacing:Theme.paddingSmall
                    SailNavAction { primary:false; compact:true; width:(parent.width-parent.spacing)/2; text:"Repeat voice"; enabled:panel.mapItem.routing.voiceEnabled; onClicked:panel.mapItem.routing.repeatGuidance() }
                }
            }
        }
        VerticalScrollDecorator {}
    }
    Column {
        id: footer
        anchors.bottom: parent.bottom
        width: parent.width
        spacing: Theme.paddingSmall
        Row {
            x: Theme.horizontalPageMargin
            width: parent.width - 2*x
            spacing: Theme.paddingSmall
            visible: panel.comparing
            SailNavAction { id:replanAction; primary:false; visible:!panel.readyToStart && (!panel.freshFix || !!panel.connectionWarning || (panel.journey && !panel.journey.offline && panel.journey.departureEpoch<=panel.now-5*60000)); width: parent.width * 0.38; text: panel.freshFix ? appInfo.localized("cmf_ui_81") : appInfo.localized("cmf_ui_80"); enabled: !panel.planner.busy; onClicked: panel.freshFix ? panel.replan() : panel.mapItem.requestSailNavLocation() }
            SailNavAction { width: parent.width * 0.31; primary:false; visible:!replanAction.visible; symbol:panel.sheetExpanded?"⌄":"⌃"; text:appInfo.localized("cmf_ui_25"); onClicked:panel.toggleSheet(!panel.sheetExpanded) }
            SailNavAction { width: replanAction.visible ? parent.width * 0.62 - parent.spacing : parent.width * 0.69-parent.spacing; text: panel.journey && panel.journey.offline ? appInfo.localized("cmf_ui_19") : appInfo.localized("cmf_ui_18"); enabled: !!panel.journey && !panel.planner.busy && (panel.readyToStart || (!panel.journey.offline && !panel.connectionWarning && panel.journey.arrivalEpoch>panel.now && panel.journey.departureEpoch>=panel.now-5*60000)); onClicked: panel.requestStart() }
        }
        SailNavAction {
                x:Theme.horizontalPageMargin;width:parent.width-2*x;primary:false
                visible:panel.guiding && !panel.sheetExpanded && !panel.boarded && panel.proposedRoutes.length>0
                text:appInfo.localized("cmf_replacement_available")
                onClicked:panel.toggleSheet(true)
            }
        Row {
            x: Theme.horizontalPageMargin; width:parent.width-2*x;spacing:Theme.paddingSmall
            visible:panel.guiding && !!panel.leg
            SailNavAction { primary:true; width: (parent.width-parent.spacing)/2; text: panel.leg && panel.leg.walk ? "Reached stop" : panel.boarded ? "I've got off" : "I've boarded"; enabled: !!panel.leg && (panel.leg.walk || panel.boarded || !panel.leg.cancelled || (panel.journey.offline && panel.offlineConfirmed)); onClicked: panel.leg.walk || panel.boarded ? panel.advance() : panel.board() }
            SailNavAction { destructive: true; primary:false; width: (parent.width-parent.spacing)/2; text: appInfo.localized("cmf_ui_89"); onClicked: panel.stop() }
        }
        Row {
            x:Theme.horizontalPageMargin; width:parent.width-2*x; spacing:Theme.paddingSmall
            visible:panel.guiding && panel.sheetExpanded
            SailNavAction { width:(parent.width-parent.spacing)/2; primary:false; text:appInfo.localized("change_start_location"); onClicked:panel.originChangeRequested() }
            SailNavAction { width:(parent.width-parent.spacing)/2; primary:false; text:appInfo.localized("change_destination"); onClicked:panel.destinationChangeRequested() }
        }
        SailNavAction {
            x:Theme.horizontalPageMargin; width:parent.width-2*x; primary:false
            visible:panel.guiding && panel.sheetExpanded
            text:appInfo.localized("cmf_swap_endpoints_label")
            Accessible.name:appInfo.localized("cmf_swap_endpoints")
            enabled:panel.endpoints.length===2
            onClicked:panel.swapRequested()
        }
        Item { width: 1; height: Theme.paddingSmall }
    }
}
