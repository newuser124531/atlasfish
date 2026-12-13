.pragma library
function catalogue() { return [
    {id:"london",name:"Greater London",detail:"Tube, buses, DLR, trams, Elizabeth line, Overground and rail",live:"TfL live boards and journey planning",feeds:[],pending:[]},
    {id:"barcelona",name:"Greater Barcelona",detail:"Metro, buses, FGC, Rodalies and trams",live:"International journeys and optional TMB predictions",feeds:[
        {key:"FGC",name:"FGC rail and metro",detail:"S1, S2 and other FGC scheduled services",file:"city-FGC.json"},
        {key:"TBX",name:"Trambaix",detail:"Western tram network",file:"tram-TBX.json"},
        {key:"TBS",name:"Trambesòs",detail:"Eastern tram network",file:"tram-TBS.json"},
        {key:"AMB",name:"AMB metropolitan buses (beta)",detail:"Bounded scheduled import; large feeds may be rejected",file:"city-AMB.json"},
        {key:"TMB",name:"TMB metro and buses (beta)",detail:"Requires authorised TMB credentials; bounded scheduled import",file:"city-TMB.json",credentials:true}
    ],pending:[]}
] }
function byId(id) { var a=catalogue();for(var i=0;i<a.length;i++)if(a[i].id===id)return a[i];return null }
function inLondon(p) { return p&&typeof p.lat==='number'&&typeof p.lon==='number'&&p.lat>=51.25&&p.lat<=51.75&&p.lon>=-0.55&&p.lon<=0.35 }
function inBarcelona(p) { return p&&typeof p.lat==='number'&&typeof p.lon==='number'&&p.lat>=40.9&&p.lat<=42.0&&p.lon>=1.4&&p.lon<=3.1 }
function forPoint(p) {return inLondon(p)?"london":inBarcelona(p)?"barcelona":""}
