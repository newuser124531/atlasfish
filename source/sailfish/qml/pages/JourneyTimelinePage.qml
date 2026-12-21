import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
import "JourneySummary.js" as Summary

Page {
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    id: page
    allowedOrientations: Orientation.All
    property QtObject controller
    property var journey: controller.journey
    property bool guiding: controller.guiding
    function fmt(t) { return t > 0 ? Qt.formatDateTime(new Date(t), "ddd hh:mm") : "" }
    function state(i) { return !guiding ? "Planned" : i < controller.legIndex ? "Completed" : i === controller.legIndex ? "Current" : "Upcoming" }
    SilicaFlickable {
        anchors.fill: parent; contentHeight: content.height; clip: true
        Column {
            id: content; width: parent.width; spacing: Theme.paddingSmall
            SailNavHeader { title: appInfo.localized("cmf_ui_92") }
            Label { x: Theme.horizontalPageMargin; width: parent.width-2*x; visible: !!controller.connectionWarning; text: controller.connectionWarning; textFormat: Text.PlainText; color: Theme.errorColor; wrapMode: Text.Wrap }
            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                spacing: Theme.paddingSmall
                SailNavAction {
                    id: refreshTimes
                    width: (parent.width - parent.spacing) / 2
                    primary: false
                    compact: true
                    text: appInfo.localized("cmf_ui_refresh_times")
                    visible: !!page.journey && page.journey.provider === "Transitous" && !page.journey.offline && !page.journey.scheduledOnly && !!page.journey.id
                    enabled: !controller.planner.busy
                    onClicked: controller.refresh(false)
                }
                SailNavAction {
                    width: refreshTimes.visible ? refreshTimes.width : parent.width
                    primary: false
                    compact: true
                    text: appInfo.localized("cmf_ui_51")
                    enabled: !!page.journey
                    onClicked: controller.shareRequested()
                }
            }
            Label { x: Theme.horizontalPageMargin; width: parent.width-2*x; visible: !!controller.info; text: controller.info; textFormat: Text.PlainText; wrapMode: Text.Wrap; color: Style.accent(Theme.colorScheme===Theme.LightOnDark); font.pixelSize: Theme.fontSizeSmall }
            Label { x: Theme.horizontalPageMargin; width: parent.width-2*x; text: page.journey ? page.journey.status + " • Fetched " + page.fmt(page.journey.updatedEpoch) : appInfo.localized("cmf_ui_journey_ended"); font.pixelSize: Theme.fontSizeSmall; wrapMode: Text.Wrap; color: Style.muted(Theme.colorScheme===Theme.LightOnDark); textFormat: Text.PlainText }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; text:page.journey ? "Data: " + page.journey.provider + (page.journey.credits ? " · " + page.journey.credits : "") : ""; wrapMode:Text.Wrap; textFormat:Text.PlainText; font.pixelSize:Theme.fontSizeExtraSmall; color:Theme.secondaryColor }
            Repeater {
                model: page.journey ? page.journey.legs : []
                Item {
                    id: card; width: content.width; height: details.height + 2*Theme.paddingSmall
                    property var detail: modelData
                    property int journeyLeg: index
                    Rectangle { x: Theme.horizontalPageMargin; width: Math.max(2, Theme.paddingSmall/4); height: parent.height; radius: width/2; color: card.detail.walk ? Theme.secondaryColor : card.detail.color || Theme.highlightColor }
                    Column {
                        id: details; x: Theme.horizontalPageMargin + Theme.paddingMedium; width: parent.width-x-Theme.horizontalPageMargin; spacing: Theme.paddingSmall/2
                        Label { width: parent.width; font.weight: Font.Medium; font.pixelSize: Theme.fontSizeSmall; text: page.state(card.journeyLeg) + " · " + Summary.brief(card.detail,function(k,args){return appInfo.localized(k,args||[])}); textFormat: Text.PlainText; color: page.state(card.journeyLeg) === "Current" ? Theme.highlightColor : Theme.primaryColor; wrapMode: Text.Wrap }
                        Label { width: parent.width; font.pixelSize: Theme.fontSizeSmall; text: (page.journey.networkOnly ? "" : page.fmt(card.detail.departureEpoch)+"  ") + controller.stopName(card.detail.from) + "\n" + (page.journey.networkOnly ? "" : page.fmt(card.detail.arrivalEpoch)+"  ") + controller.stopName(card.detail.to); textFormat: Text.PlainText; wrapMode: Text.Wrap }
                        Label { width: parent.width; visible: !card.detail.walk; text: (card.detail.headsign ? appInfo.localized("cmf_ui_towards",[card.detail.headsign]) + " • " : "") + (card.detail.from.platform ? appInfo.localized("cmf_ui_platform",[String(card.detail.from.platform)]) + " • " : "") + (card.detail.cancelled ? "Cancelled at last fetch" : page.journey.networkOnly ? "No timetable • estimated travel time" : page.journey.offline ? "Saved times" : card.detail.realTime ? (controller.stale ? "Stale prediction" : "Live at last fetch") : (page.journey.provider === "HERE" || page.journey.provider === "TfL" || page.journey.provider === "TMB") ? "Scheduled estimate" : appInfo.localized("cmf_ui_scheduled")); font.pixelSize: Theme.fontSizeSmall; textFormat: Text.PlainText; color: card.detail.cancelled ? Theme.errorColor : Theme.secondaryColor; wrapMode: Text.Wrap }
                        Label { width: parent.width; visible: !!card.detail.incidents; text: card.detail.incidents ? "Provider incident: " + card.detail.incidents : ""; textFormat: Text.PlainText; wrapMode: Text.Wrap; color: Theme.errorColor; font.pixelSize: Theme.fontSizeSmall }
                        Repeater {
                            model: card.detail.stops || []
                            Label { width: parent.width; text: (page.guiding && card.journeyLeg === controller.legIndex && controller.boarded && index < controller.passedStops ? "Passed (confirmed/estimated) • " : "") + page.fmt(modelData.arrivalEpoch || modelData.departureEpoch) + "  " + controller.stopName(modelData); font.pixelSize: Theme.fontSizeSmall; textFormat: Text.PlainText; wrapMode: Text.Wrap; color: Style.muted(Theme.colorScheme===Theme.LightOnDark) }
                        }
                        Button { anchors.horizontalCenter: parent.horizontalCenter; visible: !card.detail.walk && !page.journey.networkOnly; text: appInfo.localized("cmf_ui_57"); enabled: !controller.planner.busy; onClicked: controller.boardRequested(card.detail.from, card.detail.line, card.detail.headsign || "") }
                        SailNavSectionHeader { text: appInfo.localized("cmf_ui_57"); visible: !card.detail.walk && controller.canChangeLeg(card.journeyLeg) && (card.detail.alternatives || []).length > 0 }
                        Repeater {
                            model: controller.canChangeLeg(card.journeyLeg) ? card.detail.alternatives || [] : []
                            Button {
                                width: parent.width
                                text: page.fmt(modelData.departureEpoch) + " – " + page.fmt(modelData.arrivalEpoch)
                                enabled: controller.alternativeFits(card.journeyLeg, modelData)
                                onClicked: { if (controller.changeDeparture(card.journeyLeg, modelData)) pageStack.pop() }
                            }
                        }
                        Label { width: parent.width; visible: !card.detail.walk && controller.canChangeLeg(card.journeyLeg) && (card.detail.alternatives || []).length === 0; text: "Check station departures or replan."; wrapMode: Text.Wrap; color: Style.muted(Theme.colorScheme===Theme.LightOnDark); font.pixelSize: Theme.fontSizeExtraSmall }
                    }
                }
            }
            Label { x: Theme.horizontalPageMargin; width: parent.width-2*x; text: page.journey && page.journey.networkOnly ? "No timetable. Check station signs." : "Replan after changing departures."; font.pixelSize: Theme.fontSizeExtraSmall; color: Style.muted(Theme.colorScheme===Theme.LightOnDark); wrapMode: Text.Wrap }
            Item { width: 1; height: Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
