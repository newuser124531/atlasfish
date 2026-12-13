.pragma library
// Pure, deterministic journey calculations. No network or platform dependencies.
function validPoint(p) {
    return !!p && typeof p.lat === "number" && typeof p.lon === "number" &&
        isFinite(p.lat) && isFinite(p.lon) && Math.abs(p.lat) <= 90 && Math.abs(p.lon) <= 180
}
function distance(a, b) {
    if (!validPoint(a) || !validPoint(b)) return Infinity
    var k = Math.PI / 180
    var x = Math.sin((b.lat-a.lat)*k/2), y = Math.sin((b.lon-a.lon)*k/2)
    var h = x*x + Math.cos(a.lat*k)*Math.cos(b.lat*k)*y*y
    return 12742000*Math.asin(Math.sqrt(Math.max(0, Math.min(1,h))))
}
function freshFix(p, now, maxAccuracy) {
    return validPoint(p) && typeof p.received === "number" && isFinite(p.received) &&
        now-p.received >= -5000 && now-p.received < 30000 &&
        typeof p.accuracy === "number" && p.accuracy > 0 && p.accuracy <= maxAccuracy
}
function locationStatus(p, now, maxAccuracy, localize) {
    var waiting=localize?localize("cmf_ui_83",[]):"Waiting for location"
    if (!validPoint(p) || typeof p.received !== "number" || !isFinite(p.received) || p.received <= 0) return waiting
    var age=now-p.received
    if (age < -5000) return waiting
    if (age >= 30000) {
        var seconds=String(Math.floor(age/1000))
        return localize?localize("cmf_location_last_update",[seconds]):"Last location update: "+seconds+" s ago."
    }
    if (typeof p.accuracy !== "number" || !isFinite(p.accuracy) || p.accuracy <= 0 || p.accuracy > maxAccuracy) return waiting
    return p.simulated ? "Simulation location" : "Location accuracy approximately " + Math.round(p.accuracy) + " m."
}

// Confirm only the next unpassed stop, using two distinct, close fixes. Never jump past stops.
// A duplicate fix, clock tick or a nearby later stop is not evidence that a service has moved.
function stopProgress(stops, passed, evidence, fix, now) {
    var empty = {passed:passed, count:0, last:0}
    if (!freshFix(fix, now, 45) || passed >= stops.length) return empty
    var radius = Math.max(30, Math.min(60, fix.accuracy*1.35))
    if (distance(fix,stops[passed]) > radius) return empty
    if (passed+1 < stops.length && distance(fix,stops[passed+1]) < radius) return empty
    if (passed>0 && distance(fix,stops[passed-1]) < radius) return empty
    if (evidence.passed !== passed || evidence.count === 0 || fix.received < evidence.last || fix.received-evidence.last > 25000)
        return {passed:passed,count:1,last:fix.received}
    if (fix.received-evidence.last < 1000) return evidence
    return {passed:passed+1,count:0,last:fix.received}
}
function sameStop(a,b) {
    if (!a || !b) return false
    if (a.stopId && b.stopId) return a.stopId === b.stopId
    return !!a.name && a.name === b.name && distance(a,b) < 150
}
function exactStop(a,b) { return !!a && !!b && !!a.stopId && a.stopId === b.stopId }
function epoch(t) { return typeof t === "number" && isFinite(t) && t > 0 }
function validLeg(l) { return !!l && epoch(l.departureEpoch) && epoch(l.arrivalEpoch) && l.arrivalEpoch >= l.departureEpoch }
function scheduleTime(stop) {
    if (!stop) return 0
    return stop.scheduledArrivalEpoch || stop.scheduledDepartureEpoch || 0
}
function nextScheduledStop(leg, passed, now) {
    var stops=leg.stops||[]
    // Only use actual scheduled fields, not cached predicted times.
    for (var i=passed;i<stops.length;i++) {
        var t=scheduleTime(stops[i])
        if (epoch(t) && t>=now && t-now<=12*3600000) return stops[i]
    }
    return null
}
function connectionIssue(journey, index, boarded) {
    if (!journey || journey.offline || !journey.legs) return ""
    var legs=journey.legs
    for(var i=Math.max(0,index);i<legs.length;i++) {
        var l=legs[i]
        if (!l.walk && l.cancelled) return (i===index && boarded ? "Current service reported cancelled or changed: check announcements." : "Upcoming service reported cancelled: " + l.line + ". Replan when safe.")
        if (i>0 && validLeg(l) && validLeg(legs[i-1]) && l.departureEpoch < legs[i-1].arrivalEpoch)
            return "The updated times make an onward connection impossible. Replan when safe."
    }
    return ""
}
// Replace one vehicle only. Shift subsequent walking legs if necessary, preserving their duration
// and the original non-negative gaps. Never silently change another vehicle or an already active leg.
function replacement(journey, i, alt, now, guiding, current, boarded, stale) {
    if (!journey || journey.offline || !journey.legs || i<0 || i>=journey.legs.length ||
        (guiding && (i<current || (i===current && boarded))) || !validLeg(alt) || alt.walk || alt.cancelled ||
        (alt.realTime && stale) || alt.departureEpoch<=now) return null
    var legs=journey.legs, original=legs[i]
    if (!validLeg(original) || original.walk || !original.tripId || !alt.tripId || original.tripId===alt.tripId ||
        original.line!==alt.line || original.headsign!==alt.headsign || !exactStop(original.from,alt.from) || !exactStop(original.to,alt.to)) return null
    if (i>0) {
        var prev=legs[i-1]
        if (!validLeg(prev)) return null
        var originalGap=Math.max(0,original.departureEpoch-prev.arrivalEpoch)
        // An access walk can use an earlier service when at least the existing short gap or
        // one minute remains. Preserve the full planned direct vehicle-to-vehicle buffer.
        var margin=prev.walk ? Math.min(originalGap,60000) : Math.max(60000,originalGap)
        if (alt.departureEpoch < prev.arrivalEpoch+margin) return null
    }
    var result=JSON.parse(JSON.stringify(journey))
    result.legs[i]=JSON.parse(JSON.stringify(alt)); result.legs[i].alternatives=[]
    for(var j=i+1;j<legs.length;j++) {
        var before=result.legs[j-1], oldBefore=legs[j-1], old=legs[j], currentLeg=result.legs[j]
        if (!validLeg(oldBefore)||!validLeg(old)) return null
        var gap=Math.max(0,old.departureEpoch-oldBefore.arrivalEpoch)
        var earliest=before.arrivalEpoch+gap
        if (!old.walk) {
            if (old.cancelled || earliest>old.departureEpoch) return null
            break
        }
        var shift=Math.max(0,earliest-old.departureEpoch)
        if (shift) {
            currentLeg.departureEpoch+=shift; currentLeg.arrivalEpoch+=shift
            // Avoid leaving stale textual times; QML renders epoch values.
            currentLeg.departure=""; currentLeg.arrival=""
        }
    }
    result.id=""; result.status="Departure changed - replan for fresh connected times"
    result.departureEpoch=result.legs[0].departureEpoch; result.arrivalEpoch=result.legs[result.legs.length-1].arrivalEpoch
    result.minutes=Math.ceil((result.arrivalEpoch-result.departureEpoch)/60000)
    return result
}

// Native pedestrian ETA is rounded to minutes. Warn, but do not switch services automatically.
function walkingRisk(journey,index,nav,now,following) {
    if (!following || !journey || journey.offline || !journey.legs || !nav || index<0 || index>=journey.legs.length || !journey.legs[index].walk) return ""
    if (typeof nav.hoursLeft!=="number" || typeof nav.minutesLeft!=="number" || !isFinite(nav.hoursLeft) || !isFinite(nav.minutesLeft) || nav.hoursLeft<0 || nav.minutesLeft<0) return ""
    var eta=now+(nav.hoursLeft*60+nav.minutesLeft)*60000
    for(var i=index+1;i<journey.legs.length;i++) {
        var next=journey.legs[i]
        if(!validLeg(next)) return ""
        if(next.walk) { eta+=next.arrivalEpoch-next.departureEpoch; continue }
        if(eta>next.departureEpoch-60000) return "Your walking ETA leaves less than a minute to board " + next.line + ". Check departures or replan."
        break
    }
    return ""
}
