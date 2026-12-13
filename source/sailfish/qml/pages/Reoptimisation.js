// Deterministic policy for active public transport replacement journeys.
.pragma library
.import "JourneyProgress.js" as Progress
function eligible(journey, legIndex, boarded, fix, now, lastAttempt, busy, enabled) {
    if (!enabled || busy || boarded || !journey || !journey.legs || journey.networkOnly ||
        !Progress.freshFix(fix, now, 80) || fix.simulated || now-lastAttempt<120000) return false
    return legIndex>=0 && legIndex<journey.legs.length
}
function validCandidate(route, from, destination, now) {
    if (!route || !route.legs || !route.legs.length || !Progress.validPoint(from) || !Progress.validPoint(destination)) return false
    var first=route.legs[0], last=route.legs[route.legs.length-1]
    if (!first || !last || !Progress.validPoint(first.from) || !Progress.validPoint(last.to)) return false
    if (Progress.distance(first.from,from)>350 || Progress.distance(last.to,destination)>350) return false
    if (route.networkOnly) return route.minutes>0 && isFinite(route.minutes)
    if (!(route.departureEpoch>=now-60000 && route.arrivalEpoch>now && route.arrivalEpoch>=route.departureEpoch)) return false
    for(var i=0;i<route.legs.length;i++) {
        var leg=route.legs[i]
        if(!Progress.validLeg(leg)||leg.cancelled||(i>0&&leg.departureEpoch<route.legs[i-1].arrivalEpoch))return false
    }
    return true
}
function canAccept(route, origin, destination, fix, now, boarded) {
    return !boarded && Progress.freshFix(fix,now,80) && !fix.simulated && Progress.distance(fix,origin)<=150 && validCandidate(route,origin,destination,now)
}
