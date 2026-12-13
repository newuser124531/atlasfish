.pragma library
function point(p){return p&&typeof p.lat==='number'&&typeof p.lon==='number'&&isFinite(p.lat)&&isFinite(p.lon)&&Math.abs(p.lat)<=85&&Math.abs(p.lon)<=180}
function current(p,now) {return point(p)&&!p.simulated&&typeof p.received==='number'&&p.received<=now&&now-p.received<=120000&&typeof p.accuracy==='number'&&p.accuracy>0&&p.accuracy<=350}
function approximate(p,now){return point(p)&&!p.simulated&&typeof p.received==='number'&&p.received<=now&&now-p.received<=120000&&typeof p.accuracy==='number'&&p.accuracy>0&&p.accuracy<=1500}
function inLondon(p){return point(p)&&p.lat>=51.25&&p.lat<=51.75&&p.lon>=-0.55&&p.lon<=0.35}
function near(p,q){if(!point(p)||!point(q))return Infinity;var k=Math.PI/180,x=Math.sin((q.lat-p.lat)*k/2),y=Math.sin((q.lon-p.lon)*k/2);return 12742000*Math.asin(Math.sqrt(Math.min(1,x*x+Math.cos(p.lat*k)*Math.cos(q.lat*k)*y*y)))}
function countdown(at,now){var min=Math.ceil((at-now)/60000);return at<=0?'—':min<0?'Passed':min===0?'Due':min+' min'}
function ordered(rows,line,direction,now){var result=[];for(var i=0;i<rows.length;i++){var r=rows[i];if(!r.stop||!(r.stop.departureEpoch>0)||r.stop.departureEpoch<now-60000&&!r.cancelled)continue;if(line&&r.line!==line)continue;if(direction&&r.headsign!==direction)continue;result.push(r)}result.sort(function(a,b){return a.stop.departureEpoch-b.stop.departureEpoch});return result.slice(0,60)}
