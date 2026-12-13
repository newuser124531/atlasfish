.pragma library
// Keep the route identifiers stable for comparison, and never mutate the itinerary.
function distance(a,b) {
    if (!a || !b || typeof a.lat !== 'number' || typeof a.lon !== 'number' || typeof b.lat !== 'number' || typeof b.lon !== 'number') return Infinity
    var k = Math.PI/180, x = Math.sin((b.lat-a.lat)*k/2), y = Math.sin((b.lon-a.lon)*k/2)
    var h=x*x+Math.cos(a.lat*k)*Math.cos(b.lat*k)*y*y
    return 12742000*Math.asin(Math.sqrt(Math.max(0,Math.min(1,h))))
}
function trimRide(leg, passed) {
    var points=leg.geometry||[], stops=leg.stops||[]
    if (!passed || passed>stops.length || points.length<3) return leg
    var cursor=0
    // Match each confirmed stop in order. Ambiguous loops or missing geometry are
    // kept intact rather than deleting part of a future ride based on a guess.
    for (var j=0;j<passed;j++) {
        var best=-1, d=90, last=-1
        for (var i=cursor;i<points.length;i++) {
            var n=distance(stops[j],points[i])
            if (n<90) {
                if (last>=0 && i-last>3) return leg
                last=i
                if (n<d) { d=n; best=i }
            }
        }
        if (best<0 || best>=points.length-1) return leg
        cursor=best
    }
    if (!cursor) return leg
    var copy={}
    for(var key in leg) copy[key]=leg[key]
    copy.geometry=points.slice(cursor)
    return copy
}
function routes(values, selected, guiding, first, passed, nativeWalk) {
    if (!guiding) return values
    var output=[]
    for(var r=0;r<values.length;r++) {
        var route=values[r], copy={}
        for(var key in route) copy[key]=route[key]
        copy.legs=[]
        if (r===selected) {
            for(var i=Math.max(0,first);i<route.legs.length;i++) {
                var leg=route.legs[i]
                if (i===first && nativeWalk && leg.walk) continue
                copy.legs.push(i===first && !leg.walk ? trimRide(leg,passed) : leg)
            }
        }
        output.push(copy)
    }
    return output
}
