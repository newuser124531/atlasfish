.pragma library
// Normalize read-only provider data into a small display model. These rows are NOT journey legs.
function text(v) { return typeof v === "string" ? v.slice(0,300) : "" }
function epoch(v) {
    if (typeof v !== "string") return 0
    // TfL sometimes sends sub-millisecond fractions; trim to three places for older Qt JS engines.
    var s = v.replace(/(\.\d{3})\d+(?=Z|[+-]\d\d:\d\d$)/,"$1")
    // Reject zone-less dates rather than interpreting them in the device timezone.
    if (!/(Z|[+-]\d\d:\d\d)$/.test(s)) return 0
    var t=Date.parse(s); return isFinite(t) && t>0 ? t : 0
}
function tflStops(payload) {
    if (!payload || !Array.isArray(payload.matches)) return null
    var out=[], seen={}
    for(var i=0;i<payload.matches.length && out.length<60;i++) {
        var r=payload.matches[i]; if (!r || typeof r!=="object") continue
        var id=text(r.id)
        if (!/^[A-Za-z0-9_-]{1,100}$/.test(id)||seen["id:"+id]||!text(r.name)) continue
        seen["id:"+id]=true
        out.push({id:id,name:text(r.name),modes:Array.isArray(r.modes)?r.modes.join(", ").slice(0,300):""})
    }
    return out
}
function tflArrivals(payload, received, now) {
    if (!Array.isArray(payload)) return null
    var out=[], seen={}
    for(var i=0;i<payload.length && out.length<150;i++) {
        var p=payload[i]; if (!p || typeof p!=="object") continue
        var at=epoch(p.expectedArrival), ts=epoch(p.timestamp), expiry=epoch(p.timeToLive)
        if (!at || at<now-15000 || (expiry && expiry<now) || p.operationType===2) continue
        var line=text(p.lineName)||text(p.lineId), name=text(p.stationName), direction=text(p.destinationName)||text(p.towards)
        if (!line || !name) continue
        var id=text(p.id)||[line,text(p.vehicleId),text(p.platformName),at].join("|")
        if (seen["id:"+id]) continue
        seen["id:"+id]=true
        out.push({at:at,line:line,name:name,direction:direction,platform:text(p.platformName),sourceTime:ts,
            fresh:!!ts && received-ts>=-60000 && received-ts<=120000 && now-ts<=120000})
    }
    out.sort(function(a,b){return a.at-b.at}); return out
}
function tflStatus(payload) {
    if (!Array.isArray(payload)) return null
    var out=[]
    for(var i=0;i<payload.length&&out.length<80;i++) {
        var p=payload[i]; if(!p || typeof p!=="object" || !text(p.name)||!Array.isArray(p.lineStatuses)) continue
        for(var j=0;j<p.lineStatuses.length&&j<8;j++) {
            var s=p.lineStatuses[j]; if (!s || typeof s!=="object") continue
            var description=text(s.statusSeverityDescription)
            if(description) out.push({line:text(p.name),status:description,reason:text(s.reason)})
        }
    }
    return out
}
function tmbArrivals(payload,received,line,stop) {
    if (!payload || payload.status!=="success" || !payload.data || !Array.isArray(payload.data.ibus)) return null
    var out=[]
    for(var i=0;i<payload.data.ibus.length&&out.length<50;i++) {
        var p=payload.data.ibus[i]; if (!p || typeof p!=="object") continue
        var sec=p["t-in-s"]
        if(typeof sec==="string" && /^\d+$/.test(sec)) sec=Number(sec)
        if(typeof sec!=="number"||!isFinite(sec)||sec<0||sec>86400) continue
        out.push({at:received+sec*1000,line:line,name:"Stop "+stop,direction:text(p.destination),platform:"",sourceTime:0,fresh:false})
    }
    out.sort(function(a,b){return a.at-b.at}); return out
}

function tflNearby(payload) {
    if(!payload||!Array.isArray(payload.stopPoints))return null
    var out=[],seen={}
    for(var i=0;i<payload.stopPoints.length;i++){
        var p=payload.stopPoints[i],id=p.naptanId||p.id||"",name=p.commonName||p.name||""
        if(typeof id!=="string"||!/^[A-Za-z0-9_-]{1,100}$/.test(id)||seen[id]||!name||typeof p.distance!=="number"||p.distance<0||p.distance>550)continue
        seen[id]=true;out.push({id:id,name:name,distance:Math.round(p.distance),modes:Array.isArray(p.modes)?p.modes.join(", "):""})
    }
    out.sort(function(a,b){return a.distance-b.distance});return out.slice(0,20)
}
