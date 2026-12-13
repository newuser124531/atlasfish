import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
Page {
    id:page
    allowedOrientations:Orientation.All
    property QtObject routing
    property string code
    property bool showNotices:false
    readonly property bool dark:Theme.colorScheme===Theme.LightOnDark
    readonly property var pack:{
        var rows=routing ? routing.voicePacks : []
        for(var i=0;i<rows.length;++i)if(rows[i].code===code)return rows[i]
        return ({})
    }
    readonly property bool shared:pack.kind==="supertonic"
    readonly property string notices:pack.installed ? routing.voicePackNotices(code) : ""
    palette.primaryColor:Style.ink(dark)
    palette.secondaryColor:Style.muted(dark)
    palette.highlightColor:Style.accent(dark)
    Rectangle { anchors.fill:parent;color:Style.surface(page.dark) }
    SilicaFlickable {
        anchors.fill:parent;contentHeight:content.height
        Column {
            id:content;width:parent.width;spacing:Theme.paddingMedium
            SailNavHeader { title:pack.name || "";description:pack.voice || "" }
            Column {
                x:Theme.horizontalPageMargin;width:parent.width-2*x;spacing:Theme.paddingMedium
                Label { width:parent.width;wrapMode:Text.Wrap;text:pack.installed ? appInfo.localized("cmf_voice_installed") : pack.downloadable ? Math.ceil(pack.bytes/1048576)+" MB" : appInfo.localized("pref_tts_unavailable");color:Style.muted(page.dark) }
                Label { width:parent.width;visible:!pack.road;wrapMode:Text.Wrap;text:appInfo.localized("cmf_voice_transit_only");color:Style.muted(page.dark) }
                Label { width:parent.width;visible:page.shared;wrapMode:Text.Wrap;text:appInfo.localized("cmf_voice_shared");color:Style.muted(page.dark) }
                SailNavAction { width:parent.width;primary:false;text:appInfo.localized("cmf_voice_notices");visible:!!pack.source;onClicked:Qt.openUrlExternally(pack.source) }
                Label { width:parent.width;visible:!!pack.bytes && !pack.installed && !pack.publisherHash;wrapMode:Text.Wrap;text:appInfo.localized("cmf_voice_checksum_missing");color:Style.muted(page.dark) }
                
                SailNavAction { width:parent.width;visible:pack.downloadable && !pack.installed;enabled:!routing.voicePackBusy && pack.publisherHash;text:appInfo.localized("download");onClicked:routing.installVoicePack(code,false) }
                Column {
                    width:parent.width;visible:routing.voicePackBusy || !!routing.voicePackError;spacing:Theme.paddingSmall
                    Label { width:parent.width;wrapMode:Text.Wrap;text:appInfo.localized(routing.voicePackBusy ? routing.voicePackStatus : routing.voicePackError) }
                    ProgressBar { width:parent.width;visible:routing.voicePackBusy;minimumValue:0;maximumValue:1;value:routing.voicePackProgress;valueText:Math.round(value*100)+"%" }
                    SailNavAction { width:parent.width;visible:routing.voicePackBusy;primary:false;text:appInfo.localized("cancel");onClicked:routing.cancelVoicePack() }
                }
                SailNavAction { width:parent.width;visible:pack.installed;enabled:!routing.voicePackBusy;text:appInfo.localized("select");onClicked:{routing.useVoicePack(code);pageStack.pop()} }
                SailNavAction { width:parent.width;visible:pack.installed;enabled:!routing.voicePackBusy;primary:false;text:appInfo.localized("planning_route_preview");onClicked:routing.previewVoicePack(code) }
                SailNavAction { width:parent.width;visible:!!page.notices;primary:false;text:appInfo.localized("cmf_voice_licences");onClicked:page.showNotices=!page.showNotices }
                Label { width:parent.width;visible:page.showNotices && !!page.notices;text:page.notices;wrapMode:Text.Wrap;textFormat:Text.PlainText;font.pixelSize:Theme.fontSizeSmall;color:Style.ink(page.dark) }
                BackgroundItem {
                    width:parent.width;visible:!pack.bundled && (pack.installed || pack.hasFiles);enabled:!routing.voicePackBusy;height:Theme.itemSizeMedium
                    Label { anchors.centerIn:parent;text:appInfo.localized("delete");color:Style.muted(page.dark) }
                    onClicked:remorse.execute(appInfo.localized("delete")+" · "+(page.shared ? "日本語 / 한국어" : pack.name),function(){routing.removeVoicePack(code)})
                    RemorseItem { id:remorse }
                }
            }
            Item { width:1;height:Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
