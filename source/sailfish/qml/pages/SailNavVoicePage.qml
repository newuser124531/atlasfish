import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
Page {
    id: page
    allowedOrientations: Orientation.All
    property QtObject routing
    readonly property bool dark: Theme.colorScheme === Theme.LightOnDark
    palette.primaryColor:Style.ink(dark)
    palette.secondaryColor:Style.muted(dark)
    palette.highlightColor:Style.accent(dark)
    palette.secondaryHighlightColor:Style.accent(dark)
    function rows(installed) {
        if (!routing) return []
        return routing.voicePacks.filter(function(row) { return row.installed === installed })
    }
    readonly property var suggestedDownload: {
        if (!routing || routing.voiceAvailable) return null
        var choices = rows(false)
        for (var i = 0; i < choices.length; ++i)
            if (choices[i].code === routing.wantedVoiceLanguage && choices[i].downloadable) return choices[i]
        for (var j = 0; j < choices.length; ++j)
            if (choices[j].code === "en" && choices[j].downloadable) return choices[j]
        return null
    }
    onStatusChanged: if (status === PageStatus.Active && routing) routing.refreshVoice()
    Connections { target:Qt.application; onActiveChanged: if(Qt.application.active && page.status===PageStatus.Active && page.routing) page.routing.refreshVoice() }
    SilicaFlickable {
        anchors.fill: parent; contentHeight: content.height
        Column {
            id:content; width:parent.width; spacing:Theme.paddingMedium
            SailNavHeader { title:appInfo.localized("cmf_ui_66") }
            TextSwitch { width:parent.width; text:appInfo.localized("pref_tts_enable_title"); checked:routing.voiceEnabled; enabled:routing.voiceAvailable; onClicked:routing.voiceEnabled=checked }
            ComboBox {
                width:parent.width; label:appInfo.localized("cmf_ui_75"); currentIndex:routing.voiceLanguageIndex
                menu:ContextMenu { Repeater { model:routing.voiceLanguages; MenuItem { text:modelData.code ? modelData.name : appInfo.localized("cmf_voice_follow"); onClicked:routing.voiceLanguage=modelData.code } } }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                color: Style.muted(page.dark)
                font.pixelSize: Style.detailSize()
                text: routing.wantedVoiceLanguageName + " · " + (routing.voiceAvailable
                      ? (routing.voiceLanguage !== routing.wantedVoiceLanguage ? routing.voiceLanguageName + " · " : "")
                        + routing.selectedVoiceName : appInfo.localized("pref_tts_unavailable"))
            }
            SailNavAction {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: !!page.suggestedDownload
                primary: false
                text: page.suggestedDownload ? appInfo.localized("download") + " · " + page.suggestedDownload.name : ""
                onClicked: pageStack.push(Qt.resolvedUrl("VoicePackDetailPage.qml"), {routing: page.routing, code: page.suggestedDownload.code})
            }
            SailNavAction {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                primary: false
                enabled: routing.voiceAvailable
                text: appInfo.localized("pref_tts_test_voice_title")
                onClicked: routing.testVoice()
            }
            Column {
                x:Theme.horizontalPageMargin;width:parent.width-2*x;spacing:Theme.paddingSmall
                visible:routing.voicePackBusy || !!routing.voicePackError
                Label { width:parent.width;wrapMode:Text.Wrap;font.pixelSize:Style.detailSize();color:Style.ink(page.dark);text:appInfo.localized(routing.voicePackBusy ? routing.voicePackStatus : routing.voicePackError) }
                ProgressBar { width:parent.width;visible:routing.voicePackBusy;minimumValue:0;maximumValue:1;value:routing.voicePackProgress;valueText:Math.round(value*100)+"%" }
                SailNavAction { width:parent.width;visible:routing.voicePackBusy;primary:false;text:appInfo.localized("cancel");onClicked:routing.cancelVoicePack() }
            }
            Repeater {
                model:[true,false]
                Column {
                    id:group
                    property bool installed:modelData
                    width:content.width;spacing:Theme.paddingSmall
                    SailNavSectionHeader { text:appInfo.localized(group.installed ? "cmf_voice_installed" : "cmf_voice_available") }
                    Repeater {
                        model:page.rows(group.installed)
                        ListItem {
                            width:group.width;contentHeight:Theme.itemSizeLarge
                            onClicked:pageStack.push(Qt.resolvedUrl("VoicePackDetailPage.qml"),{routing:page.routing,code:modelData.code})
                            Column {
                                anchors.left:parent.left;anchors.leftMargin:Theme.horizontalPageMargin
                                anchors.right:voiceState.left;anchors.rightMargin:Theme.paddingMedium;anchors.verticalCenter:parent.verticalCenter
                                Label { width:parent.width;text:modelData.name;color:Style.ink(page.dark);font.pixelSize:Style.bodySize();truncationMode:TruncationMode.Fade;textFormat:Text.PlainText }
                                Label { width:parent.width;text:modelData.voice+(!modelData.road ? " · "+appInfo.localized("cmf_voice_transit_only") : "");color:Style.muted(page.dark);font.pixelSize:Style.detailSize();truncationMode:TruncationMode.Fade;textFormat:Text.PlainText }
                            }
                            Row {
                                id: voiceState
                                anchors.right: parent.right
                                anchors.rightMargin: Theme.horizontalPageMargin
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: Theme.paddingSmall
                                Label {
                                    visible: !modelData.installed
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: Style.accent(page.dark)
                                    font.pixelSize: Style.detailSize()
                                    text: modelData.downloadable ? Math.ceil(modelData.bytes / 1048576) + " MB" : "—"
                                }
                                Icon {
                                    visible: modelData.installed || modelData.downloadable
                                    width: Theme.iconSizeSmall
                                    height: width
                                    color: Style.accent(page.dark)
                                    source: !modelData.installed ? "image://theme/icon-m-downloads" :
                                            routing.voiceLanguage === modelData.code && routing.naturalVoice ?
                                            "image://theme/icon-s-accept" : "image://theme/icon-m-enter-next"
                                }
                            }
                        }
                    }
                }
            }
            Slider { width:parent.width;label:appInfo.localized("volume");minimumValue:0;maximumValue:100;stepSize:5;value:routing.voiceVolume;valueText:Math.round(value)+"%";onValueChanged:if(routing && page.status===PageStatus.Active && routing.voiceVolume!==Math.round(value))routing.voiceVolume=Math.round(value) }
            TextSwitch { width:parent.width;text:appInfo.localized("pref_tts_street_names_title");checked:routing.announceStreets;onClicked:routing.announceStreets=checked;enabled:routing.roadVoiceAvailable }
            // External TTS is optional; natural downloaded voices remain the default.
            TextSwitch { width:parent.width;text:appInfo.localized("cmf_voice_prefer");checked:routing.preferNaturalVoice;onClicked:routing.preferNaturalVoice=checked }
            Column {
                width:parent.width;visible:!routing.preferNaturalVoice;spacing:Theme.paddingSmall
                SailNavSectionHeader { text:appInfo.localized("pref_tts_voice_title");visible:routing.voices.length>0 }
                Repeater {
                    model: routing.voices
                    SailNavChoiceRow {
                        text: modelData.name
                        selected: routing.voice === modelData.id
                        onClicked: routing.voice = modelData.id
                    }
                }
                SailNavAction { anchors.horizontalCenter:parent.horizontalCenter;width:parent.width-2*Theme.horizontalPageMargin;primary:false;text:"Speech Note";visible:routing.speechNoteInstalled;onClicked:routing.openSpeechNote() }
            }
            Item { width:1;height:Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
