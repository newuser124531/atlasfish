.pragma library
// Bounded, scheduled-only router for locally imported GTFS packs.
// Access/egress times are conservative estimates; actual pedestrian guidance uses the map engine.
function validPoint(p) { return p && typeof p.lat==='number' && typeof p.lon==='number' && isFinite(p.lat) && isFinite(p.lon) && Math.abs(p.lat)<=85 && Math.abs(p.lon)<=180 }
function distance(a,b) { if(!validPoint(a)||!validPoint(b))return Infinity; var k=Math.PI/180,x=Math.sin((b.lat-a.lat)*k/2),y=Math.sin((b.lon-a.lon)*k/2); return 12742000*Math.asin(Math.sqrt(Math.min(1,x*x+Math.cos(a.lat*k)*Math.cos(b.lat*k)*y*y))) }
function point(row) {return {stopId:row[0],name:row[1],lat:row[2],lon:row[3],platform:row[4]||''}}
function walkSeconds(a,b) {var d=distance(a,b);return d<15?0:Math.ceil(d*1.65/1.15)+60}
function valid(pack,now) {return pack&&pack.schema===1&&Array.isArray(pack.stops)&&pack.stops.length<=30000&&Array.isArray(pack.trips)&&pack.trips.length<=30000&&Array.isArray(pack.services)&&pack.services.length<=30000&&Array.isArray(pack.routes)&&pack.routes.length<=10000&&(!pack.transfers||(Array.isArray(pack.transfers)&&pack.transfers.length<=100000))&&now>=pack.validFrom&&now<pack.validUntil}
function activeRuns(pack,when) {
    var runs=[],calls=0
    for(var i=0;i<pack.trips.length;i++) {
        var t=pack.trips[i], dates=pack.services[t[2]]||[], stops=t[4]
        if(!stops||stops.length<2||stops.length>300||dates.length>33)continue
        for(var j=0;j<dates.length;j++) {
            var day=dates[j]
            if(day+stops[stops.length-1][1]*1000<when || day+stops[0][2]*1000>when+8*3600000)continue
            calls+=stops.length;if(calls>350000)return null
            runs.push({trip:t,day:day})
        }
    }
    return runs
}
function makeStop(pack,call,day) {
    var s=point(pack.stops[call[0]]);s.arrivalEpoch=day+call[1]*1000;s.departureEpoch=day+call[2]*1000
    s.scheduledArrivalEpoch=s.arrivalEpoch;s.scheduledDepartureEpoch=s.departureEpoch;return s
}
function vehicle(pack,run,b,a) {
    var t=run.trip, c=t[4], r=pack.routes[t[1]], from=makeStop(pack,c[b],run.day),to=makeStop(pack,c[a],run.day),stops=[],geometry=[]
    for(var i=b+1;i<a;i++)stops.push(makeStop(pack,c[i],run.day))
    var shape=pack.shapes&&pack.shapes[t[5]], begin=c[b][5],end=c[a][5]
    if(shape&&typeof begin==='number'&&typeof end==='number'&&begin>=0&&end>begin&&end<shape.length) {
        var stride=Math.max(1,Math.ceil((end-begin)/998));for(var j=begin;j<end;j+=stride)geometry.push({lat:shape[j][0],lon:shape[j][1]});geometry.push({lat:shape[end][0],lon:shape[end][1]})
    }
    return {walk:false,routeIndex:t[1],mode:r[1],line:r[0],color:r[2],headsign:t[3],tripId:t[0]+'@'+run.day,from:from,to:to,stopCount:a-b,stops:stops,geometry:geometry,steps:[],alternatives:[],cancelled:false,realTime:false,departureEpoch:from.departureEpoch,arrivalEpoch:to.arrivalEpoch,minutes:Math.ceil((to.arrivalEpoch-from.departureEpoch)/60000)}
}
// Same route, direction and stop pair only; the existing journey controller
// validates onward connections before accepting a replacement.
function laterServices(pack,runs,leg) {
    var out=[]
    for(var i=0;i<runs.length;i++) {
        var run=runs[i],t=run.trip,c=t[4]
        if(t[1]!==leg.routeIndex||t[3]!==leg.headsign||t[0]+'@'+run.day===leg.tripId)continue
        var from=-1,to=-1
        for(var j=0;j<c.length;j++) {
            var stop=pack.stops[c[j][0]],dep=run.day+c[j][2]*1000
            if(from<0&&stop[0]===leg.from.stopId&&c[j][3]===1&&dep>leg.departureEpoch&&dep-leg.departureEpoch<=2*3600000)from=j
            else if(from>=0&&stop[0]===leg.to.stopId&&c[j][4]===1){to=j;break}
        }
        if(from>=0&&to>from) {
            out.push(vehicle(pack,run,from,to))
            out.sort(function(a,b){return a.departureEpoch-b.departureEpoch});if(out.length>3)out.pop()
        }
    }
    return out
}
function walk(a,b,dep,sec) {return {walk:true,estimatedWalk:true,mode:'Walk',line:'',from:a,to:b,departureEpoch:dep,arrivalEpoch:dep+sec*1000,minutes:Math.ceil(sec/60),geometry:[],steps:[],stops:[],realTime:false}}
function allowed(mode,prefs) {
    var keys={Metro:['SUBWAY'],Train:['SUBURBAN','REGIONAL_RAIL','LONG_DISTANCE','HIGHSPEED_RAIL','NIGHT_RAIL'],Bus:['BUS','COACH'],Tram:['TRAM'],Ferry:['FERRY'],Other:['FUNICULAR','AERIAL_LIFT','OTHER']}[mode]||[]
    if(!prefs.modes||!prefs.modes.length)return true
    for(var i=0;i<keys.length;i++)if(prefs.modes.indexOf(keys[i])>=0)return true
    return false
}
function plan(pack,endpoints,when,prefs) {
    if(!valid(pack,when))return {error:'No valid local timetable pack for this date. Import or update the pack.',routes:[]}
    if(endpoints.length!==2||!validPoint(endpoints[0])||!validPoint(endpoints[1]))return {error:'Choose an origin and destination.',routes:[]}
    prefs=prefs||{}
    if(prefs.wheelchair||prefs.accessible)return {error:'This local timetable prototype cannot validate accessible journeys. Use a verified provider.',routes:[]}
    var runs=activeRuns(pack,when);if(!runs)return {error:'This timetable is too large for the local beta. Import a smaller network.',routes:[]}
    var cap=Math.max(60,Math.min(1800,Number(prefs.walkLimit||15)*60)), maxRides=prefs.direct?1:4
    var access=[],egress=[],previous=[],results=[]
    for(var s=0;s<pack.stops.length;s++){
        var p=point(pack.stops[s]);access[s]=walkSeconds(endpoints[0],p);egress[s]=walkSeconds(p,endpoints[1]);
        if(access[s]<=cap)previous[s]={time:when+access[s]*1000,access:access[s],stop:s,prev:null}
    }
    var edges=[]
    for(var e=0;e<(pack.transfers||[]).length;e++) {
        var edge=pack.transfers[e];if(!Array.isArray(edge)||edge.length!==3)continue
        var a=edge[0],b=edge[1],sec=edge[2]
        if(a===b||!pack.stops[a]||!pack.stops[b]||pack.stops[a][5]===-1||pack.stops[b][5]===-1||typeof sec!=="number"||!isFinite(sec)||sec<=0||sec>1800)continue
        var from=point(pack.stops[a]),to=point(pack.stops[b]);if(distance(from,to)>1500)continue
        // Explicit GTFS duration is a minimum. Also allow for a conservative footpath estimate.
        sec=Math.max(60,sec,walkSeconds(from,to));if(sec>cap)continue
        edges.push({from:a,to:b,seconds:sec})
    }
    for(var round=0;round<maxRides;round++) {
        var next=[]
        for(var i=0;i<runs.length;i++) {
            var run=runs[i],t=run.trip,c=t[4],r=pack.routes[t[1]],board=-1,parent=null
            if(!allowed(r[1],prefs))continue
            for(var j=0;j<c.length;j++) {
                var call=c[j],idx=call[0],arr=run.day+call[1]*1000,dep=run.day+call[2]*1000
                if(arr>when+8*3600000)break
                if(board>=0&&j>board&&call[4]===1&&(!next[idx]||arr<next[idx].time))next[idx]={time:arr,prev:parent,run:run,b:board,a:j,stop:idx}
                var node=previous[idx],min=round===0?60:(pack.stops[idx][5]===-1?Infinity:(node&&node.transfer?60:Math.max(180,pack.stops[idx][5]||0))+60*Number(prefs.extraTransfer||0))
                if(board<0&&node&&call[3]===1&&dep>=node.time+min*1000&&dep<=when+8*3600000){
                    var sameRun=false, ancestor=node;while(ancestor){if(ancestor.run===run){sameRun=true;break}ancestor=ancestor.prev}
                    if(!sameRun){board=j;parent=node}
                }
            }
        }
        var best=null,arrive=Infinity
        for(var n=0;n<next.length;n++)if(next[n]&&egress[n]<=cap&&next[n].time+egress[n]*1000<arrive){best=next[n];arrive=best.time+egress[n]*1000}
        if(best){
            var legs=[],node=best,lines=[],wm=egress[best.stop];
            while(node.run||node.transfer){
                if(node.run)legs.unshift(vehicle(pack,node.run,node.b,node.a))
                else {var tr=node.transfer;legs.unshift(walk(point(pack.stops[tr.from]),point(pack.stops[tr.to]),node.prev.time,tr.seconds));wm+=tr.seconds}
                node=node.prev
            }
            var start=legs[0].from,end=legs[legs.length-1].to;wm+=node.access
            if(node.access>0)legs.unshift(walk(endpoints[0],start,when,node.access))
            if(egress[best.stop]>0)legs.push(walk(end,endpoints[1],best.time,egress[best.stop]))
            for(var l=0;l<legs.length;l++)if(!legs[l].walk)lines.push(legs[l].line)
            results.push({provider:'Offline timetable',localPack:pack.fileName,localTimetable:true,scheduledOnly:true,offline:false,updatedEpoch:pack.created,departureEpoch:legs[0].departureEpoch,arrivalEpoch:arrive,minutes:Math.ceil((arrive-legs[0].departureEpoch)/60000),walkMinutes:Math.ceil(wm/60),transfers:round,lines:lines.join(' • '),status:'Scheduled offline • access walks estimated',credits:pack.name+' • '+pack.source+' • '+pack.licence,legs:legs})
        }
        previous=next.slice(0)
        for(var x=0;x<edges.length;x++) {
            var tr=edges[x],source=next[tr.from];if(!source)continue
            var t=source.time+tr.seconds*1000,existing=previous[tr.to]
            var existingReady=existing?existing.time+1000*(existing.transfer?60:Math.max(180,pack.stops[tr.to][5]||0)):Infinity
            if(t+60000<existingReady)previous[tr.to]={time:t,transfer:tr,prev:source,stop:tr.to}
        }
    }
    results.sort(function(a,b){return (prefs.rank===1?a.walkMinutes-b.walkMinutes:prefs.rank===2?a.transfers-b.transfers:0)||(a.arrivalEpoch-a.departureEpoch)-(b.arrivalEpoch-b.departureEpoch)||a.arrivalEpoch-b.arrivalEpoch})
    if(!prefs._reverseSearch)for(var q=0;q<results.length;q++)for(var u=0;u<results[q].legs.length;u++)if(!results[q].legs[u].walk)results[q].legs[u].alternatives=laterServices(pack,runs,results[q].legs[u])
    return {routes:results,error:results.length?'':'No scheduled route found in this pack. Try a different time, wider walking limit or online provider.'}
}
// Reverse the schedule around the requested arrival time. Reverse pickup/dropoff
// and directed transfers as well, then restore chronological legs and geometry.
function planArriveBy(pack,endpoints,when,prefs) {
    if(!valid(pack,when))return {routes:[],error:'No valid local timetable pack for this date.'}
    prefs=prefs||{}
    var reversePrefs={};for(var key in prefs)reversePrefs[key]=prefs[key];reversePrefs._reverseSearch=true
    var pivot=2*when
    var mirror={schema:1,name:pack.name,source:pack.source,licence:pack.licence,created:pack.created,fileName:pack.fileName,timezone:pack.timezone,
        validFrom:pivot-pack.validUntil+1,validUntil:pivot-pack.validFrom+1,stops:pack.stops,routes:pack.routes,services:[],trips:[],shapes:[],transfers:[]}
    for(var s=0;s<pack.services.length;s++)mirror.services.push(pack.services[s].map(function(day){return pivot-day}))
    for(var h=0;h<(pack.shapes||[]).length;h++)mirror.shapes.push(pack.shapes[h].slice().reverse())
    for(var t=0;t<pack.trips.length;t++) {
        var old=pack.trips[t],calls=[],shape=pack.shapes&&pack.shapes[old[5]]
        for(var c=old[4].length-1;c>=0;c--) {var a=old[4][c];calls.push([a[0],-a[2],-a[1],a[4],a[3],shape&&a[5]>=0?shape.length-1-a[5]:-1])}
        mirror.trips.push([old[0],old[1],old[2],old[3],calls,old[5]])
    }
    for(var x=0;x<(pack.transfers||[]).length;x++){var tr=pack.transfers[x];mirror.transfers.push([tr[1],tr[0],tr[2]])}
    var result=plan(mirror,[endpoints[1],endpoints[0]],when,reversePrefs),out=[]
    function flipStop(p) {
        var s={};for(var k in p)s[k]=p[k]
        if(p.departureEpoch>0)s.arrivalEpoch=pivot-p.departureEpoch
        if(p.arrivalEpoch>0)s.departureEpoch=pivot-p.arrivalEpoch
        if(p.scheduledDepartureEpoch>0)s.scheduledArrivalEpoch=pivot-p.scheduledDepartureEpoch
        if(p.scheduledArrivalEpoch>0)s.scheduledDepartureEpoch=pivot-p.scheduledArrivalEpoch
        return s
    }
    for(var n=0;n<result.routes.length;n++) {
        var j=result.routes[n];j.legs.reverse();var lines=[]
        for(var i=0;i<j.legs.length;i++) {
            var l=j.legs[i],dep=l.departureEpoch,arr=l.arrivalEpoch,from=l.from;l.from=flipStop(l.to);l.to=flipStop(from)
            l.departureEpoch=pivot-arr;l.arrivalEpoch=pivot-dep;l.geometry=(l.geometry||[]).slice().reverse();l.stops=(l.stops||[]).slice().reverse().map(flipStop)
            l.alternatives=[]
            if(!l.walk){var at=l.tripId.lastIndexOf('@');l.tripId=l.tripId.slice(0,at+1)+(pivot-Number(l.tripId.slice(at+1)));lines.push(l.line)}
        }
        // Reserve a minute for initial boarding in real chronological time.
        if(j.legs[0].walk){j.legs[0].departureEpoch-=60000;j.legs[0].arrivalEpoch-=60000}
        j.departureEpoch=j.legs[0].departureEpoch-(j.legs[0].walk?0:60000)
        j.arrivalEpoch=j.legs[j.legs.length-1].arrivalEpoch
        if(j.departureEpoch<pack.validFrom||j.arrivalEpoch>when||j.arrivalEpoch>=pack.validUntil)continue
        j.minutes=Math.ceil((j.arrivalEpoch-j.departureEpoch)/60000);j.lines=lines.join(' • ')
        var runs=activeRuns(pack,j.departureEpoch)
        if(runs)for(var k=0;k<j.legs.length;k++)if(!j.legs[k].walk)j.legs[k].alternatives=laterServices(pack,runs,j.legs[k])
        out.push(j)
    }
    out.sort(function(a,b){return (prefs.rank===1?a.walkMinutes-b.walkMinutes:prefs.rank===2?a.transfers-b.transfers:0)||(a.arrivalEpoch-a.departureEpoch)-(b.arrivalEpoch-b.departureEpoch)||b.departureEpoch-a.departureEpoch})
    return {routes:out,error:out.length?'':'No scheduled route reaches the destination by this time in the installed pack.'}
}
function departures(pack,position,when) {
    if(!valid(pack,when)||!validPoint(position))return []
    var runs=activeRuns(pack,when),rows=[];if(!runs)return []
    for(var i=0;i<runs.length;i++){
        var run=runs[i],t=run.trip,r=pack.routes[t[1]],c=t[4]
        for(var j=0;j<c.length-1;j++){
            var s=c[j],dep=run.day+s[2]*1000
            if(s[3]!==1||dep<when||dep>when+3*3600000||distance(position,point(pack.stops[s[0]]))>350)continue
            rows.push({stop:point(pack.stops[s[0]]),line:r[0],mode:r[1],headsign:t[3],departureEpoch:dep})
        }
    }
    rows.sort(function(a,b){return a.departureEpoch-b.departureEpoch});return rows.slice(0,40)
}

// Compare independent networks without inventing transfers across them.
function rankAcross(routes,prefs,arriveBy) {
    prefs=prefs||{};
    return routes.slice(0).sort(function(a,b){return (prefs.rank===1?a.walkMinutes-b.walkMinutes:prefs.rank===2?a.transfers-b.transfers:0)||(a.arrivalEpoch-a.departureEpoch)-(b.arrivalEpoch-b.departureEpoch)||(arriveBy?b.departureEpoch-a.departureEpoch:a.arrivalEpoch-b.arrivalEpoch)}).slice(0,4);
}
