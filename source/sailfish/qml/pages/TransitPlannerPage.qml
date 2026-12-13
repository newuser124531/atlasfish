import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Page {
    palette.primaryColor: Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor: Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)

    id: page
    allowedOrientations: Orientation.All
    property var endpoints: []
    property QtObject planner
    property int initialMode: 0
    property string initialProvider: ""
    property bool autoFind: true
    property bool autoTried: false
    property bool requested: false
    property bool moreOptions: false
    property bool optionsChanged: false
    property bool nativeOffer: false
    property string service: initialProvider === "HERE" || initialProvider === "Transitous" ? initialProvider : planner && planner.preferredProvider === "HERE" ? "HERE" : "Transitous"
    property date journeyDate: new Date(Date.now()+30*60000)
    readonly property bool dark: Theme.colorScheme === Theme.LightOnDark
    readonly property bool ready: !!planner && (planner.networkOffline() || (service === "HERE" ? planner.hereAllowed && planner.hasHereKey : true))
    signal routesReady(var endpoints, int mode, double epoch)
    signal nativeRouteRequested(var endpoints)
    Rectangle { anchors.fill:parent; z:-1; color:Style.surface(page.dark) }
    NetworkFallback { id:networkSearch; planner:page.planner }
    function requestRoutes() {
        if (!planner || planner.busy || requested || endpoints.length!==2) return
        requested=true; nativeOffer=false
        if (planner.requestOfflineNetwork()) return
        var date=Qt.formatDateTime(journeyDate,"yyyy-MM-dd HH:mm")
        if(service==="HERE")planner.requestHere(endpoints,whenBox.currentIndex,date,"")
        else planner.request(endpoints,whenBox.currentIndex,date)
    }
    function switchService() {
        showResults.stop()
        if(planner.busy){requested=false;planner.cancel()}
        service=service==="HERE"?"Transitous":"HERE"
        if(ready)requestRoutes()
    }
    function chooseDate() {
        var d=pageStack.push(datePicker,{date:journeyDate})
        d.accepted.connect(function(){var v=new Date(d.date);v.setHours(journeyDate.getHours(),journeyDate.getMinutes(),0,0);journeyDate=v})
    }
    function chooseTime() {
        var d=pageStack.push(timePicker,{hour:journeyDate.getHours(),minute:journeyDate.getMinutes()})
        d.accepted.connect(function(){var v=new Date(journeyDate.getTime());v.setHours(d.hour,d.minute,0,0);journeyDate=v})
    }
    Component {id:datePicker;DatePickerDialog{}}
    Component {id:timePicker;TimePickerDialog{}}
    Timer {id:autoSearch;interval:150;onTriggered:if(page.status===PageStatus.Active&&page.ready&&!planner.busy)page.requestRoutes()}
    function maybeAutoSearch(){if(status===PageStatus.Active&&autoFind&&!autoTried&&ready&&!planner.busy){autoTried=true;autoSearch.interval=100;autoSearch.restart()}}
    onStatusChanged:{if(status===PageStatus.Active&&optionsChanged){optionsChanged=false;autoSearch.interval=150;autoSearch.restart()}else maybeAutoSearch()}
    onReadyChanged:maybeAutoSearch()
    Connections {target:page.planner;onChanged:{
        if(!page.requested)return
        if(planner.networkFallback){page.nativeOffer=true;networkSearch.begin(page.endpoints);return}
        if(!planner.busy){page.requested=false;if(planner.itineraries.length&&planner.error==="")showResults.restart()}
    }}
    Timer {id:showResults;interval:1;onTriggered:if(pageStack.currentPage===page){page.routesReady(page.endpoints,whenBox.currentIndex,page.journeyDate.getTime());pageStack.pop()}}
    Component.onDestruction:{autoSearch.stop();showResults.stop();if(requested&&planner&&planner.busy){requested=false;planner.cancel()}}
    SilicaFlickable {anchors.fill:parent;contentHeight:content.height;clip:true
        Column {id:content;width:parent.width;spacing:Theme.paddingMedium
            SailNavHeader {title:appInfo.localized("cmf_ui_91")}
            Rectangle {x:Theme.horizontalPageMargin;width:parent.width-2*x;height:locations.height+2*Theme.paddingMedium;radius:Theme.paddingMedium;color:Style.card(page.dark)
                Column {id:locations;x:Theme.paddingMedium;y:Theme.paddingMedium;width:parent.width-2*x;spacing:Theme.paddingSmall
                    Label {width:parent.width;text:"From: "+(page.endpoints.length===2?page.endpoints[0].name||"Selected point":"");textFormat:Text.PlainText;wrapMode:Text.Wrap;color:Style.muted(page.dark);font.pixelSize:Theme.fontSizeSmall}
                    Label {width:parent.width;text:"To: "+(page.endpoints.length===2?page.endpoints[1].name||"Selected point":"");textFormat:Text.PlainText;wrapMode:Text.Wrap;color:Style.ink(page.dark);font.bold:true}
                }
            }
            ComboBox {id:whenBox;width:parent.width;label:appInfo.localized("elevation_profile_time");currentIndex:page.initialMode;enabled:!planner.busy
                menu:ContextMenu{MenuItem{text:appInfo.localized("cmf_ui_27")}MenuItem{text:"Depart at"}MenuItem{text:appInfo.localized("cmf_ui_28")}}
            }
            Row {x:Theme.horizontalPageMargin;width:parent.width-2*x;spacing:Theme.paddingSmall;visible:whenBox.currentIndex!==0
                SailNavAction {primary:false;width:(parent.width-parent.spacing)/2;text:Qt.formatDate(page.journeyDate,Qt.DefaultLocaleShortDate);enabled:!planner.busy;onClicked:page.chooseDate()}
                SailNavAction {primary:false;width:(parent.width-parent.spacing)/2;text:Qt.formatTime(page.journeyDate,"hh:mm");enabled:!planner.busy;onClicked:page.chooseTime()}
            }
            SailNavAction {anchors.horizontalCenter:parent.horizontalCenter;width:parent.width-2*Theme.horizontalPageMargin; text:planner.busy?"Cancel":"Find journeys";enabled:planner.busy||page.ready;onClicked:{if(planner.busy){showResults.stop();page.requested=false;planner.cancel()}else page.requestRoutes()}}
            BusyIndicator {anchors.horizontalCenter:parent.horizontalCenter;running:planner.busy;visible:running;size:BusyIndicatorSize.Medium}
            Label {x:Theme.horizontalPageMargin;width:parent.width-2*x;visible:planner.busy;wrapMode:Text.Wrap;text:planner.networkFallback?"Finding offline routes…":"Finding journeys…";color:Style.muted(page.dark);font.pixelSize:Theme.fontSizeSmall}
            SailNavAction {anchors.horizontalCenter:parent.horizontalCenter;width:parent.width-2*Theme.horizontalPageMargin;primary:false;compact:true;text:"Use "+(page.service==="HERE"?"Transitous":"HERE");visible:page.moreOptions&&!planner.networkOffline()&&!planner.networkFallback;onClicked:page.switchService()}
            Label {x:Theme.horizontalPageMargin;width:parent.width-2*x;visible:!page.ready&&!planner.busy;wrapMode:Text.Wrap;color:Style.muted(page.dark);text:page.service==="HERE"?"Configure your HERE key in Settings.":"";font.pixelSize:Theme.fontSizeSmall}
            SailNavSettingItem {title:"Service settings";detail:page.service+" · Default: "+planner.preferredProvider;visible:!page.ready||page.moreOptions;onClicked:pageStack.push(Qt.resolvedUrl("ProviderSettingsPage.qml"),{planner:page.planner,advanced:true})}
            SailNavSettingItem {title:"Service options";detail:page.moreOptions?"Hide":"";onClicked:page.moreOptions=!page.moreOptions}
            SailNavSettingItem {title:appInfo.localized("cmf_ui_5");enabled:!planner.busy;onClicked:{var d=pageStack.push(Qt.resolvedUrl("TransitPreferencesPage.qml"),{planner:page.planner});d.accepted.connect(function(){page.optionsChanged=true})}}
            Label {x:Theme.horizontalPageMargin;width:parent.width-2*x;visible:!!planner.error&&!planner.busy;wrapMode:Text.Wrap;color:Style.gold(page.dark);textFormat:Text.PlainText;text:planner.error}
            SailNavAction {anchors.horizontalCenter:parent.horizontalCenter;width:parent.width-2*Theme.horizontalPageMargin;primary:false;visible:!planner.busy&&(page.nativeOffer||planner.networkOffline());text:appInfo.localized("cmf_ui_86");onClicked:{page.nativeRouteRequested(page.endpoints);pageStack.pop()}}
            Item {width:1;height:Theme.paddingLarge}
        }
        VerticalScrollDecorator {}
    }
}
