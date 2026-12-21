import QtQuick 2.6
import Sailfish.Silica 1.0

MapButton {
    id: button
    property QtObject routing
    signal settingsRequested()
    readonly property bool available: !!routing && routing.voiceAvailable
    readonly property bool speakingEnabled: available && routing.voiceEnabled

    visible: appInfo.voiceSupported && !!routing
    source: speakingEnabled ? "image://theme/icon-m-speaker-on" : "image://theme/icon-m-speaker-mute"
    highlighted: speakingEnabled
    description: appInfo.localized(!available ? "pref_tts_enable_title"
                                 : speakingEnabled ? "navigation_mute_voice" : "navigation_unmute_voice")
    onClicked: {
        if (available)
            routing.voiceEnabled = !routing.voiceEnabled
        else
            settingsRequested()
    }
}
