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
    property QtObject planner
    property var mapPoint: ({})
    property var home: ({})
    property var work: ({})
    property string message: ""
    signal directions(var place, int mode)
    signal chooseRequested(string key)
    signal addressRequested(string key)
    signal currentRequested(string key)
    function refresh() { home=planner.personalPlace("home"); work=planner.personalPlace("work") }
    function save(key) { message=planner.setPersonalPlace(key,mapPoint)?"Saved privately on this device.":"Could not save this place."; refresh() }
    Component.onCompleted: refresh()
    onStatusChanged: if(status===PageStatus.Active && planner) refresh()
    Rectangle { anchors.fill:parent; color:Style.surface(Theme.colorScheme===Theme.LightOnDark) }
    SilicaFlickable {
        anchors.fill:parent; contentHeight:content.height
        Column {
            id:content; width:parent.width; spacing:Theme.paddingMedium
            SailNavHeader { title:appInfo.localized("cmf_ui_31") }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; text:page.mapPoint.lat!==undefined?"Selected place: "+page.mapPoint.name:"Choose an address or a point on the map."; textFormat:Text.PlainText; wrapMode:Text.Wrap; font.pixelSize:Theme.fontSizeSmall; color:Style.muted(Theme.colorScheme===Theme.LightOnDark) }
            Repeater {
                model:[{key:"home",title:appInfo.localized("cmf_ui_32"),saved:page.home},{key:"work",title:appInfo.localized("cmf_ui_33"),saved:page.work}]
                Rectangle {
                    id:card; property var place:modelData.saved; property string key:modelData.key
                    x:Theme.horizontalPageMargin; width:content.width-2*x; height:inside.height+2*Theme.paddingMedium; radius:Theme.paddingMedium; color:Style.card(Theme.colorScheme===Theme.LightOnDark)
                    Column {
                        id:inside; x:Theme.paddingMedium; y:Theme.paddingMedium; width:parent.width-2*x; spacing:Theme.paddingSmall
                        Label { text:modelData.title; color:Style.gold(Theme.colorScheme===Theme.LightOnDark); font.bold:true }
                        Label { width:parent.width; text:card.place.lat!==undefined?(card.place.name||modelData.title):appInfo.localized("cmf_ui_34"); textFormat:Text.PlainText; wrapMode:Text.Wrap; color:Style.ink(Theme.colorScheme===Theme.LightOnDark) }
                        Row {
                            width:parent.width; spacing:Theme.paddingSmall; visible:card.place.lat!==undefined
                            SailNavAction { width:(parent.width-parent.spacing)/2; text:appInfo.localized("cmf_ui_3"); onClicked:page.directions(card.place,1) }
                            SailNavAction { width:(parent.width-parent.spacing)/2; text:appInfo.localized("cmf_ui_2"); onClicked:page.directions(card.place,3) }
                        }
                        Row {
                            width:parent.width; spacing:Theme.paddingSmall; visible:card.place.lat!==undefined
                            SailNavAction { primary:false; width:(parent.width-parent.spacing)/2; text:appInfo.localized("cmf_ui_1"); onClicked:page.directions(card.place,0) }
                            SailNavAction { primary:false; width:(parent.width-parent.spacing)/2; text:appInfo.localized("cmf_ui_4"); onClicked:page.directions(card.place,2) }
                        }
                        SailNavAction { width:parent.width; text:card.place.lat!==undefined?appInfo.localized("cmf_ui_30"):appInfo.localized("cmf_ui_29"); onClicked:page.addressRequested(card.key) }
                        SailNavAction { primary:false; width:parent.width; text:appInfo.localized("cmf_ui_35"); onClicked:page.currentRequested(card.key) }
                        SailNavAction { primary:false; width:parent.width; text:appInfo.localized("cmf_ui_36"); onClicked:page.chooseRequested(card.key) }
                        SailNavAction { primary:false; width:parent.width; visible:page.mapPoint.lat!==undefined; text:appInfo.localized("cmf_ui_37"); onClicked:page.save(card.key) }
                        SailNavAction { primary:false; destructive:true; width:parent.width; visible:card.place.lat!==undefined; text:"Clear saved place"; onClicked:pageStack.push(Qt.resolvedUrl("MessageDialog.qml"),{title:"Clear saved place?",message:"Remove this private shortcut from AtlasFish?",acceptAction:function(){page.planner.clearPersonalPlace(card.key);page.refresh()}}) }
                    }
                }
            }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; text:page.message; visible:!!text; wrapMode:Text.Wrap; color:Style.gold(Theme.colorScheme===Theme.LightOnDark) }
        }
        VerticalScrollDecorator {}
    }
}
