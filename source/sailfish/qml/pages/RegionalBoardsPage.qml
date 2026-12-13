import QtQuick 2.6
import Sailfish.Silica 1.0
import app.atlasfish 1.0
import "RegionalTransitData.js" as Data
import "DepartureLogic.js" as Logic
import "SailNavStyle.js" as Style

Page {
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    id: page
    allowedOrientations: Orientation.All
    property QtObject mainPlanner
    property int initialProvider: 0
    property int credentialRevision: 0
    Connections { target:page.mainPlanner; onChanged:page.credentialRevision++ }
    function key(name, field) { var revision=page.credentialRevision; return field.text.trim() || (mainPlanner ? mainPlanner.sessionCredential(name) : "") }
    property string stationName: ""
    property var nearbyPoint:({})
    property bool initialSearch:false
    function nearby(){if(client.busy||!Logic.inLondon(nearbyPoint))return;clear();client.nearbyTfL(nearbyPoint.lat,nearbyPoint.lon,page.key("tfl",tflKey))}
    onStatusChanged:if(status===PageStatus.Active&&!initialSearch&&london&&Logic.inLondon(nearbyPoint)){initialSearch=true;nearbyTimer.start()}
    Timer {id:nearbyTimer;interval:200;onTriggered:page.nearby()}
    Rectangle {anchors.fill:parent;color:Style.surface(Theme.colorScheme===Theme.LightOnDark)}
    property double now: Date.now()
    property var matches: []
    property var rows: []
    property string message: ""
    property string requestedStop: ""
    property string requestedLine: ""
    property string chosenName: ""
    property bool london: provider.currentIndex === 0
    function fmt(t) { return t>0 ? Qt.formatDateTime(new Date(t),"ddd hh:mm") : "" }
    function clear() { matches=[]; rows=[]; message="" }
    function requestTfL(id, name) {
        if(client.busy) return
        stopId.text=id; chosenName=name; clear(); client.arrivalsTfL(id,page.key("tfl",tflKey))
    }
    RegionalTransit {
        id: client
        onChanged: {
            if(busy || error!=="" || received<=0) return
            page.now=Date.now()
            var result=null
            if(kind==="tfl-search") { result=Data.tflStops(payload); page.matches=result||[] }
            else if(kind==="tfl-nearby") { result=Data.tflNearby(payload); page.matches=result||[] }
            else if(kind==="tfl-arrivals") { result=Data.tflArrivals(payload,received,page.now); page.rows=result||[] }
            else if(kind==="tfl-status") { result=Data.tflStatus(payload); page.rows=result||[] }
            else if(kind==="tmb-bus") { result=Data.tmbArrivals(payload,received,page.requestedLine,page.requestedStop); page.rows=result||[] }
            page.message=result===null ? "The response format was not recognised. Use the international departure board instead." : result.length===0 ? "No matching information returned." : ""
        }
    }
    Timer { interval: 10000; repeat:true; running:page.status===PageStatus.Active; onTriggered: page.now=Date.now() }
    Component.onDestruction: if(client.busy) client.cancel()
    SilicaFlickable {
        anchors.fill: parent; contentHeight: content.height; clip:true
        Column {
            id: content; width:parent.width; spacing:Theme.paddingMedium
            SailNavHeader { title: page.london?"London departures":"Barcelona bus predictions" }

            ComboBox {
                id: provider; label:"Provider"; width:parent.width; currentIndex:page.initialProvider; enabled:!client.busy
                menu: ContextMenu {
                    MenuItem { text:"London - TfL" }
                    MenuItem { text:"Barcelona - TMB buses" }
                }
                onCurrentIndexChanged: page.clear()
            }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; text:page.london ? "Choose a nearby stop or search by name. TfL predictions show expected arrivals; check destination and platform." : "Choose a bus line and stop."; wrapMode:Text.Wrap; color:Theme.secondaryColor; font.pixelSize:Theme.fontSizeSmall }
            Column {
                width:parent.width; visible:page.london; spacing:Theme.paddingSmall
                TextField { id:tflKey; visible:false; width:parent.width; label:"TfL app key (optional)"; placeholderText:"Optional API key"; echoMode:TextInput.Password; enabled:!client.busy; inputMethodHints:Qt.ImhNoPredictiveText|Qt.ImhNoAutoUppercase|Qt.ImhHiddenText }
                SailNavAction { anchors.horizontalCenter:parent.horizontalCenter; width:parent.width-2*Theme.horizontalPageMargin; visible:Logic.inLondon(page.nearbyPoint); text:"Find nearby stops"; enabled:!client.busy; onClicked:page.nearby() }
                TextField { id:station; width:parent.width; label:"Station or stop name"; placeholderText:"e.g. Oxford Circus"; text:page.stationName; enabled:!client.busy; inputMethodHints:Qt.ImhNoAutoUppercase }
                Button { anchors.horizontalCenter:parent.horizontalCenter; text:"Find TfL stops"; enabled:!client.busy&&station.text.trim()!==""; onClicked:{page.clear();client.searchTfL(station.text,page.key("tfl",tflKey))} }
                Repeater {
                    model:page.london?page.matches:[]
                    BackgroundItem {
                        width:parent.width; height:matchLabel.height+2*Theme.paddingMedium; enabled:!client.busy
                        Label { id:matchLabel; x:Theme.horizontalPageMargin; anchors.verticalCenter:parent.verticalCenter; width:parent.width-2*x; text:modelData.name+(typeof modelData.distance==="number"?" · "+modelData.distance+" m":"")+(modelData.modes?"\n"+modelData.modes:""); textFormat:Text.PlainText; wrapMode:Text.Wrap; font.pixelSize:Theme.fontSizeSmall }
                        onClicked: page.requestTfL(modelData.id,modelData.name)
                    }
                }
                TextField { id:stopId; visible:false; width:parent.width; label:"TfL stop identifier"; placeholderText:"NaPTAN code"; enabled:!client.busy; inputMethodHints:Qt.ImhNoPredictiveText|Qt.ImhNoAutoUppercase }
                Button { anchors.horizontalCenter:parent.horizontalCenter; text:"Refresh predictions"; visible:stopId.text.trim()!==""; enabled:!client.busy&&stopId.text.trim()!==""; onClicked:page.requestTfL(stopId.text,"") }
                Button { anchors.horizontalCenter:parent.horizontalCenter; text:"Tube and rail service status"; enabled:!client.busy; onClicked:{page.clear();client.statusTfL(page.key("tfl",tflKey))} }
            }
            Column {
                width:parent.width; visible:!page.london; spacing:Theme.paddingSmall
                TextField { id:tmbId; visible:false; width:parent.width; label:"TMB application ID"; placeholderText:"Application ID"; echoMode:TextInput.Password; enabled:!client.busy; inputMethodHints:Qt.ImhNoPredictiveText|Qt.ImhNoAutoUppercase|Qt.ImhHiddenText }
                TextField { id:tmbKey; visible:false; width:parent.width; label:"TMB application key"; placeholderText:"Application key"; echoMode:TextInput.Password; enabled:!client.busy; inputMethodHints:Qt.ImhNoPredictiveText|Qt.ImhNoAutoUppercase|Qt.ImhHiddenText }
                TextField { id:busStop; width:parent.width; label:"Bus stop code"; placeholderText:"Stop code on sign"; inputMethodHints:Qt.ImhDigitsOnly; enabled:!client.busy }
                TextField { id:busLine; width:parent.width; label:"Bus line"; placeholderText:"e.g. V19"; enabled:!client.busy; inputMethodHints:Qt.ImhNoPredictiveText|Qt.ImhNoAutoUppercase }
                Button { anchors.horizontalCenter:parent.horizontalCenter; text:"Get bus predictions"; enabled:!client.busy&&page.key("tmbId",tmbId)!==""&&page.key("tmbKey",tmbKey)!==""&&busStop.text!==""&&busLine.text!==""; onClicked:{page.clear();page.requestedLine=busLine.text.trim();page.requestedStop=busStop.text.trim();client.busTmb(page.requestedStop,page.requestedLine,page.key("tmbId",tmbId),page.key("tmbKey",tmbKey))} }
            }
            BusyIndicator { anchors.horizontalCenter:parent.horizontalCenter; running:client.busy; visible:running; size:BusyIndicatorSize.Medium }
            Button { anchors.horizontalCenter:parent.horizontalCenter; visible:client.busy; text:appInfo.localized("cancel"); onClicked:client.cancel() }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; visible:(client.error!=="" && ((page.london && client.kind.indexOf("tfl-")===0) || (!page.london && client.kind==="tmb-bus")))||page.message!==""; text:client.error||page.message; wrapMode:Text.Wrap; textFormat:Text.PlainText; color:client.error!==""?Theme.errorColor:Theme.secondaryColor }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; visible:client.received>0&&page.rows.length>0; text:"Fetched "+page.fmt(client.received)+(page.now-client.received>120000?" • Old snapshot - refresh":" • Refresh manually for current information"); wrapMode:Text.Wrap; color:Theme.secondaryColor; font.pixelSize:Theme.fontSizeExtraSmall }
            Repeater {
                model:page.rows
                Column {
                    width:parent.width; spacing:Theme.paddingSmall
                    Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; font.bold:true; textFormat:Text.PlainText; wrapMode:Text.Wrap; text:modelData.status!==undefined?modelData.line+" • "+modelData.status:page.fmt(modelData.at)+"  "+modelData.line+(modelData.direction?" → "+modelData.direction:"") }
                    Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; textFormat:Text.PlainText; wrapMode:Text.Wrap; font.pixelSize:Theme.fontSizeSmall; color:Theme.secondaryColor; text:modelData.status!==undefined?modelData.reason:modelData.name+(modelData.platform?" • "+modelData.platform:"")+"\n"+(page.now-modelData.at>15000?"Prediction time passed":page.now-client.received>120000?"Stale snapshot":client.kind==="tmb-bus"?"Relative prediction at fetch; timestamp unconfirmed":modelData.fresh&&page.now-modelData.sourceTime<=120000?"Recent TfL prediction":"Prediction freshness unconfirmed") }
                    Rectangle { width:parent.width; height:1; color:Theme.rgba(Theme.secondaryColor,0.3) }
                }
            }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; text:page.london?"Powered by TfL Open Data. Predictions are not matched automatically to your selected journey.":"Data: Transports Metropolitans de Barcelona (TMB). "; wrapMode:Text.Wrap; color:Theme.secondaryColor; font.pixelSize:Theme.fontSizeExtraSmall }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; text:"Requests send the entered stop or station name and API credentials to the selected provider over HTTPS. Keys remain in application memory for this session only. No background requests."; wrapMode:Text.Wrap; color:Theme.secondaryColor; font.pixelSize:Theme.fontSizeExtraSmall }
            SailNavSettingItem { title:"Optional service settings"; visible:!page.london; onClicked:pageStack.push(Qt.resolvedUrl("ProviderSettingsPage.qml"),{planner:page.mainPlanner,advanced:true}) }
            Item { width:1;height:Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
