.pragma library
.import "JourneyProgress.js" as Progress
function minutes(leg) {
    if (!leg) return null
    if (Progress.validLeg(leg)) return Math.ceil((leg.arrivalEpoch-leg.departureEpoch)/60000)
    if (typeof leg.minutes === "number" && isFinite(leg.minutes) && leg.minutes >= 0) return Math.ceil(leg.minutes)
    return null
}
function durationLabel(leg, localize, approximate) {
    var m=minutes(leg)
    if (m === null) return ""
    return (approximate ? "≈ " : "")+(localize?localize("cmf_ui_minutes",[String(m)]):m+" min")
}
function badges(journey, localize) {
    return (journey.legs||[]).map(function(leg){
        var duration=durationLabel(leg,localize,!!journey.networkOnly||!!leg.estimatedWalk)
        if (leg.walk) return {icon:"walk",text:duration||"—"}
        var line=leg.line||leg.mode||(localize?localize("cmf_ui_2"):"Transit")
        return {text:line,duration:duration,color:leg.color||"#526B8A"}
    })
}
function distance(leg) {
    if(typeof leg.distanceMeters==="number"&&isFinite(leg.distanceMeters)&&leg.distanceMeters>=0)return {metres:leg.distanceMeters,approximate:!!leg.estimatedWalk}
    if(leg.estimatedWalk) return null
    var steps=leg.steps||[],total=0,complete=steps.length>0
    for(var i=0;i<steps.length;i++){var m=/^([0-9]+(?:\.[0-9]+)?) m$/.exec(String(steps[i].distance||""));if(!m){complete=false;break}total+=Number(m[1])}
    if(complete&&total>0)return {metres:total,approximate:true}
    var g=leg.geometry||[];total=0
    for(var j=1;j<g.length;j++){var d=Progress.distance(g[j-1],g[j]);if(!isFinite(d))return null;total+=d}
    return g.length>=2&&total>0?{metres:total,approximate:true}:null
}
function walkDistance(d){if(!d)return "";var m=d.metres<100?Math.round(d.metres):Math.round(d.metres/10)*10;return (d.approximate?"≈ ":"")+(m>=1000?(m/1000).toFixed(1)+" km":m+" m")}
function brief(leg, localize) {
    if(!leg)return ""
    var duration=durationLabel(leg,localize,!!leg.estimatedWalk||!Progress.validLeg(leg))
    if(leg.walk){var d=walkDistance(distance(leg));return (localize?localize("cmf_ui_3"):"Walk")+(d?" "+d:"")+(duration?" · "+duration:"")}
    var n=typeof leg.stopCount==="number"&&leg.stopCount>0?leg.stopCount:(leg.stops&&leg.stops.length>0?leg.stops.length+1:0)
    return (leg.line||leg.mode||"Public transport")+(leg.headsign?" ("+(localize?localize("cmf_ui_towards",[leg.headsign]):"towards "+leg.headsign)+")":"")+(n?" · "+(localize?localize("cmf_ui_stops",[String(n)]):n+(n===1?" stop":" stops")):"")+(duration?" · "+duration:"")
}
function cleanStation(name) {
    return String(name||"").replace(/ (Underground|Railway|Rail|DLR|Overground) Station$/i, "").replace(/ Underground$/i, "").trim()
}
function serviceName(leg) {
    var line=String(leg.line||leg.mode||"Public transport")
    var mode=String(leg.mode||"")
    // A timetable identifier is not a passenger-facing line name.
    if (/^[A-Z]{1,5}[0-9]{5,}$/.test(line)) return /train|rail/i.test(mode)?"Train":mode||"Public transport"
    if (/^(Bakerloo|Central|Circle|District|Hammersmith & City|Jubilee|Metropolitan|Northern|Piccadilly|Victoria|Waterloo & City)$/i.test(line)) return line+" line"
    return line
}
function routeNames(journey) { var a=[]; (journey.legs||[]).forEach(function(l){if(!l.walk){var n=serviceName(l);if(a.indexOf(n)<0)a.push(n)}});return a.join(" / ")||"Walk" }
function compact(leg, localize) {
    if(!leg)return {title:"",detail:"",stats:""}
    if(leg.walk)return {title:brief(leg, localize),detail:"",stats:""}
    var from=cleanStation(leg.from&&leg.from.name)||"Boarding stop not supplied"
    var to=cleanStation(leg.to&&leg.to.name)||"Alighting stop not supplied"
    var direction=cleanStation(leg.headsign)
    var n=typeof leg.stopCount==="number"&&leg.stopCount>0?leg.stopCount:(leg.stops&&leg.stops.length>0?leg.stops.length+1:0)
    return {title:serviceName(leg)+(direction?" · "+(localize?localize("cmf_ui_towards",[direction]):"towards "+direction):""),detail:from+" → "+to,stats:[n?(localize?localize("cmf_ui_stops",[String(n)]):n+(n===1?" stop":" stops")):"",durationLabel(leg,localize,!Progress.validLeg(leg))].filter(function(x){return !!x}).join(" · ")}
}
function url(p){return Progress.validPoint(p)?"https://www.openstreetmap.org/?mlat="+p.lat.toFixed(6)+"&mlon="+p.lon.toFixed(6)+"#map=17/"+p.lat.toFixed(6)+"/"+p.lon.toFixed(6):""}
function location(p){return (p.name||"Selected location")+"\n"+url(p)}
function clock(t){if(!(t>0))return "";var d=new Date(t);return d.toLocaleString()}
function journey(j,endpoints){if(!j||!j.legs)return "";var a=endpoints||[],out=["Newuser Atlas journey",(a[0]&&a[0].name||"Origin")+" → "+(a[1]&&a[1].name||"Destination"),j.networkOnly?"Offline network • approximate travel time, excluding waiting":clock(j.departureEpoch)+" – "+clock(j.arrivalEpoch)];for(var i=0;i<j.legs.length;i++){var l=j.legs[i];out.push(brief(l)+"\n"+(l.from&&l.from.name||"Origin")+" → "+(l.to&&l.to.name||"Destination"))}if(a.length===2&&url(a[1]))out.push("Destination: "+url(a[1]));out.push(j.networkOnly?"No timetable or service status. Confirm services and walking connections.":"Times are a snapshot; confirm current services.");return out.join("\n\n")}
