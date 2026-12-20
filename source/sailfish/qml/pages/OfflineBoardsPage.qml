import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
import "OfflineTimetable.js" as Local

Page {
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    Rectangle { anchors.fill: parent; z: -1; color: Style.surface(Theme.colorScheme === Theme.LightOnDark) }
    id: page
    allowedOrientations: Orientation.All
    property QtObject planner
    property var stop: ({})
    property string preferredPack: ""
    property var packs: planner ? planner.localPacks() : []
    property var rows: []
    property string message: "Choose a local timetable and inspect scheduled departures."
    property int offset: 0
    function fetch(minutes) {
        offset=minutes; rows=[]
        var name=packBox.currentIndex>=0&&packBox.currentIndex<packs.length?packs[packBox.currentIndex]:""
        try {
            var pack=planner.readLocalPack(name),when=Date.now()+minutes*60000
            if(!Local.valid(pack,when)) {message="No valid pack for this date. Import an updated GTFS timetable.";return}
            rows=Local.departures(pack,stop,when)
            message=pack.name+" • "+pack.source+" • "+pack.licence+"\nScheduled only, within 350 m of the chosen point. "+(rows.length?rows.length+" listed departures.":"No matching departures.")
        } catch(e) {message="Invalid or unsupported timetable pack."}
    }
    SilicaFlickable {
        anchors.fill: parent; contentHeight: content.height
        Column {
            id: content; width: parent.width; spacing: Theme.paddingMedium
            SailNavHeader { title: appInfo.localized("cmf_ui_61") }
            Label { x: Theme.horizontalPageMargin; width: parent.width-2*x; text: page.stop.name||"Selected map location"; wrapMode: Text.Wrap; textFormat: Text.PlainText; font.bold: true }
            ComboBox {
                id: packBox; width: parent.width; label: "Timetable pack"; currentIndex: Math.max(0,page.packs.indexOf(page.preferredPack))
                menu: ContextMenu { Repeater { model: page.packs; MenuItem { text: modelData } } }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: page.packs.length ? "Installed local packs remain available without a connection. Import updated packs before their coverage ends."
                                        : page.planner ? appInfo.localized("cmf_storage_timetable_folder", [page.planner.localPackDirectory()]) : ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
            }
            Button { anchors.horizontalCenter: parent.horizontalCenter; text: "Refresh installed packs"; onClicked: {page.packs=page.planner.localPacks();page.rows=[]} }
            Row {
                x: Theme.horizontalPageMargin; width: parent.width-2*x; spacing: Theme.paddingSmall
                Button { width: (parent.width-parent.spacing)/2; text: "Departures now"; enabled: page.packs.length>0; onClicked: page.fetch(0) }
                Button { width: (parent.width-parent.spacing)/2; text: "Later (+30 min)"; enabled: page.packs.length>0; onClicked: page.fetch(Math.min(180,page.offset+30)) }
            }
            Label { x: Theme.horizontalPageMargin; width: parent.width-2*x; text: page.message; wrapMode: Text.Wrap; textFormat: Text.PlainText; color: Style.muted(Theme.colorScheme===Theme.LightOnDark); font.pixelSize: Theme.fontSizeSmall }
            Repeater {
                model: page.rows
                Column {
                    x: Theme.horizontalPageMargin; width: parent.width-2*x; spacing: Theme.paddingSmall
                    Label { width: parent.width; text: Qt.formatDateTime(new Date(modelData.departureEpoch),"ddd hh:mm")+" • "+modelData.mode+" "+modelData.line; font.bold: true; wrapMode: Text.Wrap; textFormat: Text.PlainText }
                    Label { width: parent.width; text: modelData.stop.name+(modelData.headsign?" → "+modelData.headsign:"")+(modelData.stop.platform?" • Platform "+modelData.stop.platform:""); wrapMode: Text.Wrap; font.pixelSize: Theme.fontSizeSmall; textFormat: Text.PlainText }
                }
            }
            Item { width:1; height:Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
