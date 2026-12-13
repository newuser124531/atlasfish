// WorkerScript: convert a bounded, fixed-source GTFS archive into a scheduled-only pack.
// Never treat a frequency template as an exact departure or fabricate stop times.
function rows(text,limit,visit){
    if(!text)return [];
    text=text.replace(/^\uFEFF/,'');var records=[],fields=[],field='',quoted=false,closed=false,names=null,count=0;
    function pushField(){fields.push(field);field='';closed=false;if(fields.length>128)throw Error('Too many CSV columns')}
    function pushRow(){pushField();if(fields.length>1||fields[0]!==''){
        if(!names){names=fields;var seen=Object.create(null);names.forEach(function(n){if(!n||seen[n])throw Error('Invalid CSV header');seen[n]=true})}
        else{if(++count>limit)throw Error('Timetable table exceeds the local limit');if(fields.length!==names.length)throw Error('Malformed CSV row');var x=Object.create(null);names.forEach(function(n,i){x[n]=fields[i]});if(visit)visit(x);else records.push(x)}
    }fields=[]}
    for(var i=0;i<text.length;i++){
        var ch=text[i];
        if(quoted){if(ch==='"'){if(text[i+1]==='"'){field+='"';i++}else{quoted=false;closed=true}}else field+=ch;continue}
        if(ch===','){pushField();continue}
        if(ch==='\r'||ch==='\n'){if(ch==='\r'&&text[i+1]==='\n')i++;pushRow();continue}
        if(closed)throw Error('Malformed quoted CSV field');
        if(ch==='"'){if(field!=='')throw Error('Malformed CSV');quoted=true}else field+=ch;
        if(field.length>65536)throw Error('Oversized CSV field')
    }
    if(quoted)throw Error('Incomplete quoted CSV field');if(field||fields.length||closed)pushRow();
    return records;
}
function txt(v){return String(v||'').replace(/</g,'‹').replace(/>/g,'›').slice(0,300)}
function seconds(s){var m=/^(\d{1,2}):([0-5]\d):([0-5]\d)$/.exec(s||'');if(!m||+m[1]>71)return NaN;return +m[1]*3600+ +m[2]*60+ +m[3]}
function coordinate(y,x){return y!==''&&x!==''&&isFinite(Number(y))&&isFinite(Number(x))&&Math.abs(Number(y))<=85&&Math.abs(Number(x))<=180}
function dist(a,b){var k=Math.PI/180,u=Math.sin((a[0]-b[0])*k/2),v=Math.sin((a[1]-b[1])*k/2);return 12742000*Math.asin(Math.sqrt(Math.min(1,u*u+Math.cos(a[0]*k)*Math.cos(b[0]*k)*v*v)))}
function routeMode(type){
    var n=Number(type);if(type===''||type===undefined||!isFinite(n)||Math.floor(n)!==n)return '';
    if(n===0||n>=900&&n<1000)return 'Tram';
    if(n===1||n>=400&&n<500||n===500||n===600)return 'Metro';
    if(n===2||n>=100&&n<200||n===300)return 'Train';
    if(n===3||n>=200&&n<300||n>=700&&n<900||n===11)return 'Bus';
    if(n===4||n>=1000&&n<1100||n===1200)return 'Ferry';
    if(n===5||n===6||n===7||n===12||n>=1300&&n<1500)return 'Other';
    return '';
}
function convert(tables,meta){
    function table(name,limit,required){if(required&&!tables[name+'.txt'])throw Error('Missing '+name);return rows(tables[name+'.txt'],limit)}
    function dict(){return Object.create(null)}
    var agency=table('agency',100,true);if(!agency.length||agency.some(function(r){return r.agency_timezone!==meta.timezone}))throw Error('Unexpected agency time zone');
    var weekdays=['monday','tuesday','wednesday','thursday','friday','saturday','sunday'],daymap=dict(),services=dict();
    meta.days.forEach(function(d){daymap[d.date]=d});
    table('calendar',30000).forEach(function(r){if(!r.service_id||!/^\d{8}$/.test(r.start_date)||!/^\d{8}$/.test(r.end_date))throw Error('Invalid service calendar');var active=services[r.service_id]||(services[r.service_id]=dict());meta.days.forEach(function(d){if(d.date>=r.start_date&&d.date<=r.end_date&&r[weekdays[d.weekday]]==='1')active[d.date]=true})});
    table('calendar_dates',100000).forEach(function(r){if(!daymap[r.date])return;var active=services[r.service_id]||(services[r.service_id]=dict());if(r.exception_type==='1')active[r.date]=true;else if(r.exception_type==='2')delete active[r.date];else throw Error('Invalid service exception')});
    var serviceIds=dict(),serviceRows=[],last=-Infinity;
    Object.keys(services).sort().forEach(function(id){var dates=Object.keys(services[id]).sort();if(!dates.length)return;serviceIds[id]=serviceRows.length;serviceRows.push(dates.map(function(d){return daymap[d].base}));dates.forEach(function(d){last=Math.max(last,daymap[d].offset)})});
    if(!serviceRows.length||last<0||serviceRows.length>30000)throw Error('No current scheduled service in this timetable');
    var routes=[],routeIds=dict();table('routes',10000,true).forEach(function(r){var mode=routeMode(r.route_type);if(!r.route_id||!mode)return;var colour=/^[a-fA-F0-9]{6}$/.test(r.route_color||'')&&!/^(ffffff|000000)$/i.test(r.route_color)?r.route_color:'2676c7';if(routeIds[r.route_id]!==undefined)throw Error('Duplicate route');routeIds[r.route_id]=routes.length;routes.push([txt(r.route_short_name||r.route_long_name||r.route_id),mode,'#'+colour,r.route_id])});
    var frequency=dict();table('frequencies',30000).forEach(function(r){frequency[r.trip_id]=true});
    var trips=dict(),bad=dict(),retainedTrips=0;rows(tables['trips.txt'],100000,function(r){if(routeIds[r.route_id]===undefined||serviceIds[r.service_id]===undefined||frequency[r.trip_id])return;if(trips[r.trip_id])throw Error('Duplicate trip');if(++retainedTrips>30000)throw Error('Network exceeds the retained trip limit');trips[r.trip_id]=[r.trip_id,routeIds[r.route_id],serviceIds[r.service_id],txt(r.trip_headsign),[],r.shape_id||'']});
    var stops=[],stopIds=dict();table('stops',30000,true).forEach(function(r){if((r.location_type&&r.location_type!=='0')||!r.stop_id||!coordinate(r.stop_lat,r.stop_lon))return;if(stopIds[r.stop_id]!==undefined)throw Error('Duplicate stop');stopIds[r.stop_id]=stops.length;stops.push([r.stop_id,txt(r.stop_name||r.stop_id),Number(r.stop_lat),Number(r.stop_lon),txt(r.platform_code),0])});
    var transfers=[],transferMap=dict();table('transfers',100000).forEach(function(r){var a=stopIds[r.from_stop_id],b=stopIds[r.to_stop_id],kind=r.transfer_type||'0',sec=Number(r.min_transfer_time||0);if(a===undefined||b===undefined)return;if(kind==='3'||kind==='4'||kind==='5'||r.from_route_id||r.to_route_id||r.from_trip_id||r.to_trip_id){stops[a][5]=-1;stops[b][5]=-1;return}if(a===b){if(stops[a][5]>=0&&isFinite(sec)&&sec>=0)stops[a][5]=Math.max(sec,stops[a][5]);return}if(kind==='2'&&sec>0&&sec<=1800&&dist(stops[a].slice(2,4),stops[b].slice(2,4))<=1500){var k=a+','+b;transferMap[k]=[a,b,Math.max(sec,transferMap[k]?transferMap[k][2]:0)]}});
    Object.keys(transferMap).forEach(function(k){var e=transferMap[k];if(stops[e[0]][5]>=0&&stops[e[1]][5]>=0)transfers.push(e)});
    var retainedCalls=0;
    rows(tables['stop_times.txt'],900000,function(r){var t=trips[r.trip_id];if(!t||bad[r.trip_id])return;var stop=stopIds[r.stop_id],a=seconds(r.arrival_time),d=seconds(r.departure_time),seq=Number(r.stop_sequence);if(stop===undefined||!isFinite(a)||!isFinite(d)||a>d||!/^\d+$/.test(r.stop_sequence)||!isFinite(seq)||r.start_pickup_drop_off_window||r.end_pickup_drop_off_window){bad[r.trip_id]=true;return}if(++retainedCalls>350000)throw Error("Network exceeds the retained stop-time limit");t[4].push([stop,a,d,!r.pickup_type||r.pickup_type==='0'?1:0,!r.drop_off_type||r.drop_off_type==='0'?1:0,seq])});
    var selected=[],wanted=dict();Object.keys(trips).forEach(function(id){var t=trips[id],c=t[4];if(bad[id]||c.length<2||c.length>300)return;c.sort(function(a,b){return a[5]-b[5]});for(var j=1;j<c.length;j++)if(c[j][5]<=c[j-1][5]||c[j][1]<c[j-1][2])return;selected.push(t);if(t[5])wanted[t[5]]=true});
    if(!selected.length)throw Error('No complete fixed-time services found');if(selected.length>30000||selected.reduce(function(n,t){return n+t[4].length},0)>350000)throw Error('Network exceeds the installed timetable limit');
    var rawShapes=dict(),shapes=[],shapeIds=dict();rows(tables['shapes.txt'],900000,function(r){if(!wanted[r.shape_id])return;if(!coordinate(r.shape_pt_lat,r.shape_pt_lon)||!/^\d+$/.test(r.shape_pt_sequence))throw Error('Invalid route shape');(rawShapes[r.shape_id]||(rawShapes[r.shape_id]=[])).push([Number(r.shape_pt_sequence),Number(r.shape_pt_lat),Number(r.shape_pt_lon)])});
    Object.keys(rawShapes).forEach(function(k){var s=rawShapes[k];if(s.length<2||s.length>15000)return;s.sort(function(a,b){return a[0]-b[0]});shapeIds[k]=shapes.length;shapes.push(s.map(function(p){return p.slice(1)}))});
    var cache=dict(),budget=10000000;
    selected.forEach(function(t){var c=t[4],idx=shapeIds[t[5]],shape=shapes[idx],key=idx+'|'+c.map(function(r){return r[0]}).join(','),match=cache[key];if(!match){match=[];var cursor=0;if(shape&&budget>0){for(var i=0;i<c.length;i++){var best=-1,nearest=150,pt=stops[c[i][0]].slice(2,4);for(var j=cursor;j<shape.length&&budget>0;j++,budget--){var d=dist(pt,shape[j]);if(d<nearest){nearest=d;best=j}}if(best<0||budget<=0){match=[];break}match.push(best);cursor=best}}if(match.length!==c.length)match=c.map(function(){return -1});cache[key]=match}t[5]=idx===undefined?-1:idx;c.forEach(function(r,i){r[5]=match[i]})});
    var from=meta.days.filter(function(d){return d.offset===0})[0],until=meta.days.filter(function(d){return d.offset===Math.min(14,last+1)})[0];
    if(!from||!until)throw Error('Invalid pack dates');
    return {schema:1,name:meta.name,source:meta.source,licence:meta.licence,timezone:meta.timezone,created:meta.created,validFrom:from.midnight,validUntil:until.midnight,stops:stops,routes:routes,services:serviceRows,trips:selected,shapes:shapes,transfers:transfers};
}
if(typeof WorkerScript!=='undefined')WorkerScript.onMessage=function(m){try{WorkerScript.sendMessage({generation:m.generation,pack:JSON.stringify(convert(JSON.parse(m.tables),JSON.parse(m.meta))),error:''})}catch(e){WorkerScript.sendMessage({generation:m.generation,pack:'{}',error:String(e.message||e).slice(0,240)})}};
