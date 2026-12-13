import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style

Dialog {
    palette.primaryColor: Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor: Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)

    id: page
    property QtObject planner
    property bool persistentDefaults: false
    property var prefs: ({modes:[],rank:0,accessible:false})
    property var chosenGroups: []
    Component.onCompleted:{prefs=JSON.parse(JSON.stringify(persistentDefaults?planner.defaultPreferences:planner.preferences));chosenGroups=groups.map(function(g){return contains(g)});routeChoice=prefs.accessible?3:prefs.rank===2?1:prefs.rank===1?2:0}
    readonly property bool dark: Theme.colorScheme === Theme.LightOnDark
    property var groups: [
        {name:appInfo.localized("cmf_ui_8"), modes:["BUS","COACH"]},
        {name:appInfo.localized("cmf_ui_9"), modes:["SUBWAY"]},
        {name:appInfo.localized("cmf_ui_10"), modes:["SUBURBAN","REGIONAL_RAIL","LONG_DISTANCE","HIGHSPEED_RAIL","NIGHT_RAIL"]},
        {name:appInfo.localized("cmf_ui_11"), modes:["TRAM"]}
    ]
    property int routeChoice: 0
    function contains(group) {
        if (!prefs.modes || prefs.modes.length === 0) return false
        for (var i=0;i<group.modes.length;i++) if (prefs.modes.indexOf(group.modes[i])>=0) return true
        return false
    }
    function collectModes() {
        var result=[]
        for(var i=0;i<modes.count;i++) if(chosenGroups[i]) result=result.concat(groups[i].modes)
        return result
    }
    canAccept: !planner.busy
    onAccepted: {
        var values={modes:collectModes(),rank:routeChoice===1?2:routeChoice===2?1:0,accessible:routeChoice===3}
        if (persistentDefaults) planner.setDefaultPreferences(values)
        else planner.setPreferences(values)
    }
    Rectangle { anchors.fill:parent; z:-1; color:Style.surface(page.dark) }
    SilicaFlickable {
        anchors.fill:parent; contentHeight:content.height; clip:true
        Column {
            id:content; width:parent.width; spacing:Theme.paddingSmall
            DialogHeader { acceptText:appInfo.localized("cmf_ui_17") }
            SailNavHeader { title:page.persistentDefaults?appInfo.localized("cmf_ui_6"):appInfo.localized("cmf_ui_5") }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; text:appInfo.localized("cmf_ui_7"); font.bold:true; color:Style.ink(page.dark) }
            Repeater {
                id:modes; model:page.groups
                TextSwitch { width:parent.width; text:modelData.name; checked:!!page.chosenGroups[index]; automaticCheck:false; onClicked:{var a=page.chosenGroups.slice();a[index]=!a[index];page.chosenGroups=a} }
            }
            Rectangle { x:Theme.horizontalPageMargin; width:parent.width-2*x; height:1; color:Style.outline(page.dark) }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; text:appInfo.localized("cmf_ui_12"); font.bold:true; color:Style.ink(page.dark) }
            Repeater {
                model:[appInfo.localized("cmf_ui_13"),appInfo.localized("cmf_ui_14"),appInfo.localized("cmf_ui_15"),appInfo.localized("cmf_ui_16")]
                BackgroundItem {
                    width:content.width; height:Theme.itemSizeSmall
                    Accessible.name:modelData
                    onClicked:page.routeChoice=index
                    Rectangle { id:circle; x:Theme.horizontalPageMargin; anchors.verticalCenter:parent.verticalCenter; width:Theme.iconSizeMedium; height:width; radius:width/2; color:"transparent"; border.width:2; border.color:page.routeChoice===index?Style.accent(page.dark):Style.muted(page.dark)
                        Rectangle { anchors.centerIn:parent; width:parent.width*0.56; height:width; radius:width/2; color:Style.accent(page.dark); visible:page.routeChoice===index }
                    }
                    Label { anchors.left:circle.right; anchors.leftMargin:Theme.paddingLarge; anchors.verticalCenter:parent.verticalCenter; text:modelData; color:Style.ink(page.dark); font.pixelSize:Theme.fontSizeSmall }
                }
            }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; visible:page.routeChoice===3; text:appInfo.localized("cmf_ui_84"); color:Style.muted(page.dark); font.pixelSize:Theme.fontSizeSmall; wrapMode:Text.Wrap }
            Item { width:1; height:Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
