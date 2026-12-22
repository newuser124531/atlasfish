// Execute the production MapPage endpoint functions with small QML/service fixtures.
const fs=require('fs'),path=require('path'),vm=require('vm'),assert=require('assert');
const qml=fs.readFileSync(path.join(__dirname,'../source/sailfish/qml/pages/MapPage.qml'),'utf8');
const names=['chooseRouteEndpoint','queueRouteEndpoint','showPendingEndpoint','finishRouteMapPick','swapRouteEndpoints'];
const functions=names.map(name=>{
    const start=qml.indexOf('    function '+name+'(');
    assert(start>=0,name);
    const end=qml.indexOf('\n    }',start)+6;
    return qml.slice(start,end);
}).join('\n');
function signal(){return {callbacks:[],connect(fn){this.callbacks.push(fn)},emit(value){this.callbacks.forEach(fn=>fn(value))}}}
function setup(online=false){
    const stats={stops:0,cancels:0,picks:0,planned:[],prompts:0,pushes:0,positionRequests:0,messages:[],reverses:0,onlineRequests:[]};
    const routing={points:[{type:0,lat:51,lon:0,name:'old origin'},{type:2,lat:52,lon:1,name:'old destination'}],
        navigating:!online,pickType:-1,pickIndex:-1,routerType:0,
        get active(){return this.points.length>0},
        get canReverse(){return !this.building&&this.points.length>=2},
        reverseRoute(){stats.reverses++;this.navigating=false;this.points.reverse()},
        startPick(type,index){this.pickType=type;this.pickIndex=index;stats.picks++},
        cancelPick(){this.pickType=-1},
        setStartToMyPosition(){this.points[0]={type:0,myPosition:true}},
        pickNamedPoint(point){
            assert(this.pickType>=0);this.navigating=false;
            const index=this.points.findIndex(p=>p.type===this.pickType);
            const next=Object.assign({},point,{type:this.pickType});
            if(index>=0)this.points[index]=next;else this.points.push(next);
            this.pickType=-1;return true;
        },
        planRoute(mode,points){stats.planned.push(JSON.parse(JSON.stringify(points)));this.routerType=mode;this.navigating=false;
            this.points=points.map((p,i)=>Object.assign({},p,{type:i===0?0:2}))},
        pickPosition(lat,lon){return this.pickNamedPoint({lat,lon,name:'legacy map choice'})}
    };
    const planner={busy:false,cancel(){stats.cancels++;this.busy=false}};
    const transit={comparing:false,guiding:online,endpoints:[{lat:40,lon:2,name:'trip origin'},{lat:45,lon:3,name:'trip destination'}],
        stop(){stats.stops++;this.comparing=false;this.guiding=false;this.endpoints=[];routing.points=[];routing.navigating=false}};
    let context;
    const map={routing,transitPosition:{lat:51.5,lon:-0.1,received:Date.now(),accuracy:5,simulated:false},
        routePlanningPosition(){return Date.now()-this.transitPosition.received<30000?this.transitPosition:{}},
        chosen:[53,4],requestSailNavLocation(){stats.positionRequests++},startChoosingPosition(){context.choosingPosition=true},
        confirmChosenPosition(){context.choosingPosition=false;context.choosingRoutePoint=false;context.pendingEndpointCommit=null;return this.chosen},
        describeSailNavPoint(lat,lon){return {lat,lon,name:'map choice'}}};
    const stack={busy:false,picker:null,push(url,args){stats.pushes++;this.picker={pointPicked:signal(),currentLocationPicked:signal(),mapPickRequested:signal(),args};return this.picker},pop(){}};
    context={map,onlinePlanner:planner,transitPanel:transit,pageStack:stack,search:{hoursEpoch:0,query:'old'},
        Routing:{Start:0,Intermediate:1,Finish:2,Transit:3},PageStatus:{Active:1},status:1,lastAutomaticTransit:'',
        pendingEndpointCommit:null,pendingEndpointType:-1,pendingEndpointMissingOnly:false,
        endpointPrompt:{restart(){stats.prompts++}},Qt:{resolvedUrl:url=>url,application:{active:true}},Date,Math,
        appInfo:{localized:key=>key},Toast:{showLong(message){stats.messages.push(message)}},
        Progress:{validPoint:p=>!!p&&typeof p.lat==='number'&&typeof p.lon==='number'&&isFinite(p.lat)&&isFinite(p.lon)&&Math.abs(p.lat)<=90&&Math.abs(p.lon)<=180,
                  freshFix:(p,now,accuracy)=>!!p&&now-p.received<30000&&p.accuracy<=accuracy},
        transitKey:points=>JSON.stringify(points)};
    context.openOnlinePlanner=function(...args){stats.onlineRequests.push(JSON.parse(JSON.stringify(args)))};
    context.page=context;
    vm.createContext(context);vm.runInContext(functions,context);
    return {c:context,stats,routing,planner,transit,map,stack};
}
for(const type of [0,2]){
    const {c,stats,routing,stack}=setup();const original=JSON.stringify(routing.points);
    c.chooseRouteEndpoint(type);assert.equal(stats.pushes,1);assert(routing.navigating);
    assert.equal(JSON.stringify(routing.points),original);assert.equal(stats.picks,0);
    stack.picker.pointPicked.emit({lat:54,lon:4,name:'replacement'});
    assert(!routing.navigating);assert.equal(routing.points.find(p=>p.type===type).lat,54);
    assert.equal(routing.points.find(p=>p.type!==(type)).lat,type===0?52:51);
}
{
    const {c,stats,routing,stack,map}=setup();const original=JSON.stringify(routing.points);
    c.chooseRouteEndpoint(2);stack.picker.mapPickRequested.emit();
    assert(routing.navigating);assert.equal(stats.picks,0);assert.equal(JSON.stringify(routing.points),original);
    assert(c.pendingEndpointCommit);c.finishRouteMapPick();
    assert(!routing.navigating);assert.equal(routing.points[1].lat,map.chosen[0]);
}
{
    const {c,stats,routing,stack,map}=setup();c.chooseRouteEndpoint(0);stack.picker.mapPickRequested.emit();
    map.chosen=[];assert.equal(c.finishRouteMapPick(),false);assert(routing.navigating);assert.equal(stats.picks,0);
}
for(const point of [{lat:86,lon:1},{lat:NaN,lon:1},{lat:51,lon:181},null]){
    const {c,stats,routing,stack}=setup();c.chooseRouteEndpoint(2);stack.picker.pointPicked.emit(point);
    assert(routing.navigating);assert.equal(stats.picks,0);assert.equal(stats.messages.length,1);
}
{
    const {c,stats,routing,planner,transit,stack}=setup(true);planner.busy=true;
    c.chooseRouteEndpoint(2);assert(transit.guiding);assert.equal(stats.cancels,0);assert.equal(stats.stops,0);
    stack.picker.mapPickRequested.emit();assert(transit.guiding);assert.equal(stats.stops,0);
    c.finishRouteMapPick();assert(!transit.guiding);assert.equal(stats.cancels,1);assert.equal(stats.stops,1);
    assert.equal(stats.planned[0][0].name,'trip origin');assert.equal(stats.planned[0][1].name,'trip destination');
    assert.equal(routing.points[0].name,'trip origin');assert.equal(routing.points[1].name,'map choice');
}
{
    const {c,stats,transit,stack}=setup(true);c.chooseRouteEndpoint(0);stack.picker.mapPickRequested.emit();
    c.pendingEndpointCommit=null;c.choosingRoutePoint=false;assert(transit.guiding);assert.equal(stats.stops,0);
}
for(const type of [0,2]){
    const {c,routing,stack}=setup();c.chooseRouteEndpoint(type);stack.picker.currentLocationPicked.emit();
    const point=routing.points.find(p=>p.type===type);assert.equal(point.lat,51.5);assert.equal(point.myPosition,type===0);
}
{
    const {c,stats,routing,stack,map}=setup();map.transitPosition.received=0;
    c.chooseRouteEndpoint(2);stack.picker.currentLocationPicked.emit();assert(routing.navigating);assert.equal(stats.positionRequests,1);
}
{
    const {c,stats,routing,stack}=setup();routing.navigating=false;routing.points=[{type:0,lat:40,lon:2}];
    c.queueRouteEndpoint(2,true);stack.busy=true;c.showPendingEndpoint();assert.equal(stats.pushes,0);
    stack.busy=false;c.showPendingEndpoint();assert.equal(stats.pushes,1);assert.equal(stack.picker.args.routeTitle,'cmf_to_placeholder');
}
{
    const {c,stats}=setup();c.queueRouteEndpoint(0,true);c.showPendingEndpoint();assert.equal(stats.pushes,0);
    c.queueRouteEndpoint(0,false);c.showPendingEndpoint();assert.equal(stats.pushes,1);
}
{
    const {c,stats,routing}=setup();routing.points=[];c.queueRouteEndpoint(2,true);c.showPendingEndpoint();assert.equal(stats.pushes,0);
}
{
    const {c,stats,routing}=setup();routing.points=[{type:0,lat:40,lon:2}];
    c.queueRouteEndpoint(2,true);c.Qt.application.active=false;c.showPendingEndpoint();assert.equal(stats.pushes,0);
    c.Qt.application.active=true;c.showPendingEndpoint();assert.equal(stats.pushes,1);
}
{
    const {c,stats,routing}=setup();c.pendingEndpointType=2;c.lastAutomaticTransit='old';
    c.swapRouteEndpoints();assert.equal(stats.reverses,1);assert(!routing.navigating);
    assert.equal(routing.points[0].name,'old destination');assert.equal(c.pendingEndpointType,-1);
}
for(const busy of ['stack','pick','position','building']){
    const {c,stats,routing,stack}=setup();
    if(busy==='stack')stack.busy=true;
    if(busy==='pick')routing.pickType=0;
    if(busy==='position')c.choosingPosition=true;
    if(busy==='building')routing.building=true;
    c.swapRouteEndpoints();assert.equal(stats.reverses,0);assert.equal(stats.stops,0);
}
for(const guiding of [false,true]){
    const {c,stats,routing,transit,planner}=setup(true);
    transit.guiding=guiding;transit.comparing=!guiding;planner.busy=true;
    transit.endpoints[0].myPosition=true;
    const previous=JSON.stringify(transit.endpoints);
    c.swapRouteEndpoints();assert.equal(stats.stops,1);assert.equal(stats.cancels,1);
    assert.equal(stats.reverses,0);assert.equal(stats.onlineRequests.length,1);
    const points=stats.planned[0];assert.equal(points[0].name,'trip destination');assert.equal(points[1].name,'trip origin');
    assert.strictEqual(points[1].myPosition,false);assert.equal(points[0].lat,45);assert.equal(points[1].lat,40);
    assert.equal(stats.onlineRequests[0][1],0);assert.equal(stats.onlineRequests[0][4],0);
    assert.equal(JSON.parse(previous)[0].myPosition,true);
}
{
    const {c,stats,transit}=setup(true);transit.endpoints=[{lat:NaN,lon:0},{lat:1,lon:2}];
    c.swapRouteEndpoints();assert.equal(stats.stops,0);assert.equal(stats.onlineRequests.length,0);
}
console.log('Production endpoint picker: both endpoints during native/transit guidance, deferred commit, cancellation, '+
    'invalid-point refusal, busy providers, current position, map choice and missing-endpoint prompt timing: PASS');
console.log('Production endpoint swap: native and online planning/guidance, cancellation, fixed destination snapshot and busy/invalid refusal: PASS');
{
    const {c,stats,routing,stack,map}=setup();map.transitPosition.received=0;
    c.chooseRouteEndpoint(0);stack.picker.currentLocationPicked.emit();
    assert(routing.points[0].myPosition && routing.pickType===-1 && stats.positionRequests===1);
}
