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
    property bool advanced: false
    property string message: ""
    readonly property bool editable: !!planner && !planner.busy && !planner.credentialBusy

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height + Theme.paddingLarge
        clip: true
        Column {
            id: content
            width: parent.width
            SailNavHeader { title: appInfo.localized("cmf_ui_62") }
            ComboBox {
                width: parent.width
                label: appInfo.localized("cmf_ui_63")
                currentIndex: planner.preferredProvider === "HERE" ? 1 : 0
                enabled: !planner.busy
                menu: ContextMenu {
                    MenuItem { text: "Transitous"; onClicked: planner.setPreferredProvider("Transitous") }
                    MenuItem {
                        text: "HERE"
                        onClicked: {
                            planner.setPreferredProvider("HERE")
                            page.advanced = true
                        }
                    }
                }
            }
            TextSwitch {
                width: parent.width
                text: appInfo.localized("cmf_live_updates")
                description: appInfo.localized("cmf_live_updates_detail")
                automaticCheck: false
                checked: planner.liveJourneyUpdates
                onClicked: planner.liveJourneyUpdates = !checked
            }
            SailNavSettingItem {
                title: qsTr("HERE credentials")
                detail: page.advanced ? qsTr("Hide") : qsTr("Configure")
                onClicked: page.advanced = !page.advanced
            }
            Column {
                width: parent.width
                visible: page.advanced
                spacing: Theme.paddingSmall
                TextSwitch {
                    width: parent.width
                    text: qsTr("Enable HERE")
                    description: qsTr("Use the saved key for transport and online positioning. Charges may apply.")
                    automaticCheck: false
                    checked: planner.hereAllowed
                    enabled: page.editable
                    onClicked: planner.setHereAllowed(!checked)
                }
                TextField {
                    id: key
                    width: parent.width
                    label: qsTr("HERE API key")
                    placeholderText: planner.hasHereKey ? qsTr("Saved securely") : qsTr("Enter key")
                    echoMode: TextInput.Password
                    inputMethodHints: Qt.ImhHiddenText | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                    enabled: page.editable
                    onTextChanged: page.message = ""
                }
                Row {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    spacing: Theme.paddingSmall
                    SailNavAction {
                        width: (parent.width - parent.spacing) / 2
                        text: planner.hasHereKey ? qsTr("Replace key") : qsTr("Save key")
                        enabled: page.editable && key.text.trim() !== ""
                        onClicked: {
                            if (planner.storeHereKey(key.text))
                                key.text = ""
                            else
                                page.message = qsTr("Check the API key format.")
                        }
                    }
                    SailNavAction {
                        width: (parent.width - parent.spacing) / 2
                        primary: false
                        text: qsTr("Forget key")
                        enabled: page.editable
                        onClicked: {
                            key.text = ""
                            page.message = ""
                            planner.forgetHereKey()
                        }
                    }
                }
                SailNavAction {
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: !planner.hasHereKey
                    enabled: page.editable
                    primary: false
                    text: qsTr("Unlock saved key")
                    onClicked: {
                        page.message = ""
                        planner.loadHereKey(true)
                    }
                }
                PageLabel {
                    visible: text.length > 0
                    text: page.message || planner.credentialMessage
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    font.pixelSize: Style.detailSize()
                    color: Theme.secondaryColor
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
