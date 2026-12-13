// Pure untimed network routing. No schedule, internet, or personal data storage.
// The cost includes a boarding penalty for ranking, never a predicted wait.
function integer(n) { return typeof n==="number" && isFinite(n) && Math.floor(n)===n; }
function validPoint(p) { return p && typeof p.lat==='number' && typeof p.lon==='number' && isFinite(p.lat) && isFinite(p.lon) && Math.abs(p.lat)<=85 && Math.abs(p.lon)<=180; }
function dist(a,b) { var k=Math.PI/180, y=(b.lat-a.lat)*k, x=(b.lon-a.lon)*k*Math.cos((a.lat+b.lat)*k/2); return 6371000*Math.sqrt(x*x+y*y); }
function walkSec(d) { return Math.ceil(d*1.35/1.2); }
function modesAllowed(mode,prefs) {
    var keys={Metro:['SUBWAY'],Train:['SUBURBAN','REGIONAL_RAIL','LONG_DISTANCE','HIGHSPEED_RAIL','NIGHT_RAIL'],Bus:['BUS','COACH'],Tram:['TRAM'],Ferry:['FERRY'],Other:['FUNICULAR','AERIAL_LIFT','OTHER']}[mode]||[];
    return !prefs.modes||!prefs.modes.length||keys.some(function(k){return prefs.modes.indexOf(k)>=0;});
}
function clean(v) {return String(v||'').replace(/</g,'‹').replace(/>/g,'›').slice(0,200);}
function validate(p) {
    if(!p||p.schema!==2||typeof p.city!=='string'||!/^[a-z0-9][a-z0-9-]{0,63}$/.test(p.city)||!Array.isArray(p.bounds)||p.bounds.length!==4||!p.bounds.every(function(x){return typeof x==='number'&&isFinite(x);})||!Array.isArray(p.stops)||!p.stops.length||p.stops.length>60000||!Array.isArray(p.patterns)||!p.patterns.length||p.patterns.length>20000)throw Error('Invalid or oversized regional network.');
    if(p.bounds[0]>=p.bounds[2]||p.bounds[1]>=p.bounds[3]||Math.abs(p.bounds[0])>85||Math.abs(p.bounds[2])>85||Math.abs(p.bounds[1])>180||Math.abs(p.bounds[3])>180)throw Error('Invalid network bounds.');
    var stops=p.stops.map(function(s,i){if(!Array.isArray(s)||s.length!==3||typeof s[0]!=='string'||s[0].length>200||!validPoint({lat:s[1],lon:s[2]}))throw Error('Invalid network stop.');return {name:clean(s[0])||'Stop',lat:s[1],lon:s[2],stopId:p.city+':'+i};});
    var total=0,patterns=p.patterns.map(function(r){if(!Array.isArray(r)||r.length!==5||['Metro','Train','Bus','Tram','Ferry','Other'].indexOf(r[0])<0||typeof r[1]!=='string'||typeof r[2]!=='string'||typeof r[3]!=='string'||!Array.isArray(r[4])||r[4].length<2||r[4].length>1000)throw Error('Invalid route pattern.');total+=r[4].length;if(total>1000000)throw Error('Network too large.');var prefix=[0];r[4].forEach(function(c,i){if(!Array.isArray(c)||c.length!==3||!integer(c[0])||!stops[c[0]]||!integer(c[1])||c[1]<0||c[1]>3||!integer(c[2])||c[2]<0||c[2]>14400||(i===0&&c[2]!==0)||(i>0&&c[2]===0))throw Error('Invalid route call.');if(i)prefix.push(prefix[i-1]+c[2]);});return {mode:r[0],line:clean(r[1]),headsign:clean(r[2]),color:/^#[0-9a-fA-F]{6}$/.test(r[3])?r[3]:'#315F82',calls:r[4],prefix:prefix};});
    return {stops:stops,patterns:patterns};
}
function inBounds(p,b) {return p.lat>=b[0]&&p.lat<=b[2]&&p.lon>=b[1]&&p.lon<=b[3];}
function makeWalk(a,b,sec){return {walk:true,estimatedWalk:true,mode:'Walk',line:'',from:a,to:b,minutes:Math.max(1,Math.ceil(sec/60)),distanceMeters:Math.round(dist(a,b)*1.35),departureEpoch:0,arrivalEpoch:0,geometry:[a,b],steps:[],stops:[],realTime:false};}
function plan(pack,endpoints,prefs) {
    prefs=prefs||{};
    if(!endpoints||endpoints.length!==2||!validPoint(endpoints[0])||!validPoint(endpoints[1]))return {routes:[],error:'Choose two valid locations.'};
    if(prefs.accessible||prefs.wheelchair||prefs.scheduledOnly)return {routes:[],error:'Offline network cannot verify accessibility or a specific timetable.'};
    var data;try{data=validate(pack);}catch(e){return {routes:[],error:String(e.message||e)};}
    if(!endpoints.every(function(p){return inBounds(p,pack.bounds);}))return {routes:[],error:'Both endpoints must be within an installed regional network.'};
    var points=data.stops,patterns=data.patterns.filter(function(r){return modesAllowed(r.mode,prefs);});
    var walkLimit=Math.max(60,Math.min(1800,Number(prefs.walkLimit||15)*60)),rides=prefs.direct?1:4;
    var previous=[],egress=[],grid=Object.create(null),results=[],seen=Object.create(null);
    var scale=Math.cos((pack.bounds[0]+pack.bounds[2])*Math.PI/360)*111195,cell=350;
    function gx(p){return Math.floor(p.lon*scale/cell);}function gy(p){return Math.floor(p.lat*111195/cell);}function key(x,y){return x+','+y;}
    function score(time,walk){return time+(Number(prefs.rank)===1?2*walk:0);}
    function put(arr,i,node){if(!arr[i]||node.cost<arr[i].cost)arr[i]=node;}
    points.forEach(function(p,i){var a=walkSec(dist(endpoints[0],p)),b=walkSec(dist(endpoints[1],p));egress[i]=b;if(a<=walkLimit)previous[i]={cost:score(a,a),time:a,walk:a,access:a,stop:i,prev:null};var k=key(gx(p),gy(p));if(!grid[k])grid[k]=[];grid[k].push(i);});
    function neighbours(i){var p=points[i],x=gx(p),y=gy(p),found=[];for(var dx=-2;dx<=2;dx++)for(var dy=-2;dy<=2;dy++){var a=grid[key(x+dx,y+dy)]||[];for(var j=0;j<a.length;j++){var idx=a[j];if(idx===i)continue;var d=dist(p,points[idx]);if(d<=350)found.push([idx,Math.max(30,walkSec(d))]);}}found.sort(function(a,b){return a[1]-b[1];});return found.slice(0,32);}
    var nearCache=[];
    function journey(node,lastWalk,round){var legs=[],end=node,lines=[];while(node&&node.prev){if(node.ride){var r=node.ride,from=points[r.calls[node.b][0]],to=points[r.calls[node.a][0]],geometry=[],stops=[];for(var k=node.b;k<=node.a;k++){var p=points[r.calls[k][0]];geometry.push(p);if(k>node.b&&k<node.a)stops.push(p);}legs.unshift({walk:false,mode:r.mode,line:r.line||r.mode,headsign:r.headsign,color:r.color,from:from,to:to,stops:stops,stopCount:node.a-node.b,geometry:geometry,geometryApproximate:true,minutes:Math.max(1,Math.ceil((r.prefix[node.a]-r.prefix[node.b])/60)),departureEpoch:0,arrivalEpoch:0,realTime:false,steps:[],alternatives:[]});}else if(node.transfer){legs.unshift(makeWalk(points[node.prev.stop],points[node.stop],node.transfer));}node=node.prev;}
        if(node&&node.access>0)legs.unshift(makeWalk(endpoints[0],points[node.stop],node.access));if(lastWalk>0)legs.push(makeWalk(points[end.stop],endpoints[1],lastWalk));
        legs.forEach(function(l){if(!l.walk)lines.push(l.line);});var id=legs.filter(function(l){return !l.walk;}).map(function(l){return l.line+'|'+l.from.stopId+'|'+l.to.stopId;}).join(';');if(seen[id])return;seen[id]=true;
        results.push({provider:'Offline network',networkOnly:true,offline:true,scheduledOnly:false,updatedEpoch:Number(pack.created)||0,departureEpoch:0,arrivalEpoch:0,minutes:Math.max(1,Math.ceil((end.time+lastWalk)/60)),walkMinutes:Math.ceil((end.walk+lastWalk)/60),transfers:round-1,lines:lines.join(' • '),status:'Offline network • estimated travel time, excluding waiting • check service signs',credits:clean(pack.source||'OpenStreetMap contributors (ODbL)'),legs:legs,rankCost:end.cost+score(lastWalk,lastWalk)});}
    for(var round=1;round<=rides;round++){
        var next=[];
        patterns.forEach(function(r){var best=null,board=-1,bestBase=Infinity;for(var j=0;j<r.calls.length;j++){var c=r.calls[j],idx=c[0],t=r.prefix[j];if(best&&j>board&&(c[1]&2)){var ride=t-r.prefix[board],time=best.time+ride;put(next,idx,{cost:best.cost+ride+240+(round>1?Math.max(0,Math.min(5,Number(prefs.extraTransfer)||0))*60:0),time:time,walk:best.walk,stop:idx,prev:best,ride:r,b:board,a:j});}var candidate=previous[idx];if(candidate&&(c[1]&1)&&candidate.cost-t<bestBase){best=candidate;board=j;bestBase=candidate.cost-t;}}});
        var endings=[];next.forEach(function(n,i){if(egress[i]<=walkLimit)endings.push(n);});endings.sort(function(a,b){return a.cost+score(egress[a.stop],egress[a.stop])-b.cost-score(egress[b.stop],egress[b.stop]);});for(var e=0;e<Math.min(3,endings.length);e++)journey(endings[e],egress[endings[e].stop],round);
        previous=next.slice();if(round===rides)break;
        next.forEach(function(n,i){var ns=nearCache[i]||(nearCache[i]=neighbours(i));ns.forEach(function(pair){var s=pair[1];if(s<=walkLimit)put(previous,pair[0],{cost:n.cost+score(s,s),time:n.time+s,walk:n.walk+s,stop:pair[0],prev:n,transfer:s});});});
    }
    results.sort(function(a,b){return (Number(prefs.rank)===1?a.walkMinutes-b.walkMinutes:Number(prefs.rank)===2?a.transfers-b.transfers:0)||a.minutes-b.minutes||a.transfers-b.transfers||a.rankCost-b.rankCost;});return {routes:results.slice(0,4),error:results.length?'':'No connected route in the installed network. Coverage may be incomplete.'};
}
// WorkerScript runs on a separate QML worker thread. Tests load this same file.
if(typeof WorkerScript!=='undefined')WorkerScript.onMessage=function(m){var result;try{var args=JSON.parse(m.args);result=plan(JSON.parse(m.pack),args.endpoints,args.prefs);}catch(e){result={routes:[],error:'Could not read the installed network.'};}WorkerScript.sendMessage({token:m.token,routes:JSON.stringify(result.routes),error:result.error});};
