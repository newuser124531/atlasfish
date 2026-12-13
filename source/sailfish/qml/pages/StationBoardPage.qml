import QtQuick 2.6
import Sailfish.Silica 1.0
import app.atlasfish 1.0
import "SailNavStyle.js" as Style
import "DepartureLogic.js" as Logic
import "JourneySummary.js" as Summary
import "OfflineTimetable.js" as Local
Page {
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    id:page
    allowedOrientations:Orientation.All
    property QtObject mainPlanner
    property QtObject mapItem
    property var stop:({})
    property var mapPoint:({})
    property bool followLocation:false
    property string lineFilter:""
    property string directionFilter:""
    property bool filterService:lineFilter!==""
    property var favouriteRows:[]
    property var offlineRows:[]
    property bool offlineMode:false
    property bool attempted:false
    property bool londonOpened:false
    property int requestOffset:0
    property double now:Date.now()
    property string localMessage:""
    readonly property bool dark:Theme.colorScheme===Theme.LightOnDark
    readonly property var rows:!attempted?[]:Logic.ordered(offlineMode?offlineRows:client.departureRows,filterService?lineFilter:"",filterService?directionFilter:"",now+requestOffset*60000-60000)
    function resolvePoint(){
        if(!followLocation)return Logic.point(stop)?stop:mapPoint
        var fix=mapItem?mapItem.planningPosition:({})
        if(Logic.approximate(fix,Date.now()))return {lat:fix.lat,lon:fix.lon,name:fix.accuracy>350?"Approximate location":"Near you",accuracy:fix.accuracy}
        return ({})
    }
    function localDepartures(p,when){
        var all=[],names=mainPlanner.localPacks();for(var i=0;i<names.length;i++){
            var pack=mainPlanner.readLocalPack(names[i]);if(!Local.valid(pack,when))continue
            var rr=Local.departures(pack,p,when)
            for(var j=0;j<rr.length;j++){var d=rr[j];d.stop.departureEpoch=d.departureEpoch;d.realTime=false;d.packName=pack.name;all.push(d)}
        }
        offlineRows=all
    }
    function fetch(offset){
        if(client.busy)return
        var p=resolvePoint();if(!Logic.point(p)){localMessage="Finding your location… Choose Map point if you prefer.";if(mapItem)mapItem.requestSailNavLocation();return}
        attempted=true;requestOffset=offset;localMessage="";now=Date.now()
        if(offlineMode){try{localDepartures(p,now+offset*60000);if(!offlineRows.length)localMessage="No scheduled departures nearby in installed packs."}catch(e){localMessage="Could not read the installed timetable."};return}
        if(client.networkOffline()){localMessage="Departure times require an Internet connection.";return}
        client.departures(p,now+offset*60000)
    }
    function choosePosition(useCurrent){
        if(client.busy)client.cancel();followLocation=useCurrent;attempted=false;filterService=false;stop=useCurrent?({}):mapPoint;offlineRows=[];fetch(0)
    }
    TransitPlanner { id:client }
    Timer { interval:page.attempted?10000:1000; repeat:true; running:Qt.application.active && page.status===PageStatus.Active; onTriggered:{page.now=Date.now();if(!page.attempted&&!client.busy&&Logic.point(page.resolvePoint()))page.fetch(0)} }
    onStatusChanged:if(status===PageStatus.Active&&!attempted){if(mapItem&&followLocation)mapItem.requestSailNavLocation();initialFetch.restart()}
    Timer { id:initialFetch; interval:200; onTriggered:if(Qt.application.active && page.status===PageStatus.Active && !page.attempted)page.fetch(0) }
    Component.onCompleted:{favouriteRows=mainPlanner.favouriteStops();offlineMode=false;initialFetch.start()}
    Component.onDestruction:if(client.busy)client.cancel()
    Rectangle { anchors.fill:parent;color:Style.surface(page.dark) }
    SilicaFlickable { anchors.fill:parent; contentHeight:content.height; clip:true
        Column { id:content;width:parent.width;spacing:Theme.paddingSmall
            SailNavHeader { title:appInfo.localized("cmf_ui_57") }
            Row { x:Theme.horizontalPageMargin;width:parent.width-2*x;spacing:Theme.paddingSmall
                SailNavAction { width:(parent.width-parent.spacing)/2;primary:page.followLocation;text:appInfo.localized("downloader_near_me_subtitle");onClicked:page.choosePosition(true) }
                SailNavAction { width:(parent.width-parent.spacing)/2;primary:!page.followLocation;text:appInfo.localized("core_placepage_unknown_place");onClicked:page.choosePosition(false) }
            }
            Label { x:Theme.horizontalPageMargin;width:parent.width-2*x;text:page.followLocation?(page.resolvePoint().accuracy>350?"Approximate location · ±"+Math.round(page.resolvePoint().accuracy)+" m":"Near your current location"):Summary.cleanStation(page.stop.name||page.mapPoint.name||"Selected point");font.bold:true;wrapMode:Text.Wrap;color:Style.ink(page.dark);textFormat:Text.PlainText }
            Row { x:Theme.horizontalPageMargin;width:parent.width-2*x;spacing:Theme.paddingSmall
                SailNavAction { width:(parent.width-parent.spacing)/2;primary:false;text:client.busy?"Cancel":"Refresh now";onClicked:client.busy?client.cancel():page.fetch(0) }
                SailNavAction { width:(parent.width-parent.spacing)/2;primary:false;text:"Later +30 min";enabled:!client.busy;onClicked:page.fetch(Math.min(360,page.requestOffset+30)) }
            }
            TextSwitch { width:parent.width;visible:page.lineFilter!=="";text:"Only "+page.lineFilter;checked:page.filterService;onCheckedChanged:page.filterService=checked }
            BusyIndicator { anchors.horizontalCenter:parent.horizontalCenter;running:client.busy;visible:running;size:BusyIndicatorSize.Medium }
            Label { x:Theme.horizontalPageMargin;width:parent.width-2*x;visible:!!page.localMessage||!!client.error&&!page.offlineMode;text:page.localMessage||client.error;color:Style.gold(page.dark);wrapMode:Text.Wrap;textFormat:Text.PlainText;font.pixelSize:Theme.fontSizeSmall }
            Label { x:Theme.horizontalPageMargin;width:parent.width-2*x;visible:!page.offlineMode&&client.boardUpdated>0;text:"Updated "+Qt.formatTime(new Date(client.boardUpdated),"hh:mm")+" · "+(page.now-client.boardUpdated>120000?"Old snapshot":"Refresh for new predictions");color:Style.muted(page.dark);font.pixelSize:Theme.fontSizeExtraSmall;wrapMode:Text.Wrap }
            Label { x:Theme.horizontalPageMargin;width:parent.width-2*x;visible:page.attempted&&!client.busy&&!page.rows.length&&!page.localMessage&&!client.error;text:"No upcoming departures found at this location.";wrapMode:Text.Wrap;color:Style.muted(page.dark) }
            Repeater { model:page.rows
                Rectangle { id:departureCard; x:Theme.horizontalPageMargin;width:content.width-2*x;height:departureText.height+2*Theme.paddingMedium;radius:Theme.paddingSmall;color:Style.card(page.dark)
                    Column { id:departureText;x:Theme.paddingMedium;y:Theme.paddingMedium;width:parent.width-2*x;spacing:Theme.paddingSmall/2
                        Row { width:parent.width;spacing:Theme.paddingSmall
                            Label { width:parent.width-departureTime.width-parent.spacing;font.bold:true;wrapMode:Text.Wrap;color:Style.ink(page.dark);textFormat:Text.PlainText;font.pixelSize:Theme.fontSizeSmall;text:Summary.serviceName(modelData)+(modelData.headsign?" → "+Summary.cleanStation(modelData.headsign):"") }
                            Label { id:departureTime;text:modelData.cancelled?"Cancelled":Logic.countdown(modelData.stop.departureEpoch,page.now);color:modelData.cancelled?Theme.errorColor:Style.gold(page.dark);font.bold:true;font.pixelSize:Theme.fontSizeSmall }
                        }
                        Label { width:parent.width;wrapMode:Text.Wrap;textFormat:Text.PlainText;font.pixelSize:Theme.fontSizeExtraSmall;color:Style.muted(page.dark);text:Summary.cleanStation(modelData.stop.name)+(modelData.stop.platform?" · "+appInfo.localized("cmf_ui_platform",[String(modelData.stop.platform)]):"")+" · "+Qt.formatTime(new Date(modelData.stop.departureEpoch),"hh:mm")+" · "+(modelData.realTime&&!page.offlineMode&&page.now-client.boardUpdated<=120000?"Live at fetch":modelData.realTime&&!page.offlineMode?"Old prediction":appInfo.localized("cmf_ui_scheduled")) }
                    }
                    MouseArea { anchors.fill:parent;onPressAndHold:{page.localMessage=page.mainPlanner.saveFavouriteStop(modelData.stop)?"Stop saved":"Could not save this stop";page.favouriteRows=page.mainPlanner.favouriteStops()} }
                }
            }
            SailNavSectionHeader { text:"Favourite stops";visible:page.favouriteRows.length>0 }
            Repeater { model:page.favouriteRows; SailNavSettingItem { title:modelData.name||"Saved stop";onClicked:{if(client.busy)client.cancel();page.followLocation=false;page.stop=modelData;page.filterService=false;page.fetch(0)} } }
            Label { x:Theme.horizontalPageMargin;width:parent.width-2*x;visible:page.rows.length>0;text:"Hold a departure to save its stop. Times are snapshots; check service signs.";color:Style.muted(page.dark);wrapMode:Text.Wrap;font.pixelSize:Theme.fontSizeExtraSmall }
            Item { width:1;height:Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
