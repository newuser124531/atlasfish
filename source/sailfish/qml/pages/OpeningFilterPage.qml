import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
Dialog {
    id: page
    property double epoch: -1
    property date chosen: new Date(epoch > 0 ? epoch : Date.now())
    // The initial suggestion is local to the dialog. Cancel leaves the search untouched.
    property string choice: epoch > 0 ? "specific" : "now"
    readonly property double selectedEpoch: choice === "now" ? 0 : choice === "specific" ? chosen.getTime() : -1
    readonly property bool dark: Theme.colorScheme === Theme.LightOnDark
    palette.primaryColor: Style.ink(dark)
    palette.secondaryColor: Style.muted(dark)
    palette.highlightColor: Style.accent(dark)

    function chooseDate() {
        var picker = pageStack.push(datePicker, { date: chosen })
        picker.accepted.connect(function() {
            var next = new Date(picker.date)
            next.setHours(chosen.getHours(), chosen.getMinutes(), 0, 0)
            chosen = next
            choice = "specific"
        })
    }

    function chooseTime() {
        var picker = pageStack.push(timePicker, { hour: chosen.getHours(), minute: chosen.getMinutes() })
        picker.accepted.connect(function() {
            var next = new Date(chosen.getTime())
            next.setHours(picker.hour, picker.minute, 0, 0)
            chosen = next
            choice = "specific"
        })
    }

    Component { id: datePicker; DatePickerDialog {} }
    Component { id: timePicker; TimePickerDialog {} }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height
        clip: true
        Column {
            id: content
            width: parent.width
            spacing: Theme.paddingMedium
            DialogHeader { acceptText: appInfo.localized("cmf_ui_17") }
            SailNavHeader { title: appInfo.localized("cmf_ui_40") }
            SailNavChoiceRow {
                text: appInfo.localized("cmf_ui_38")
                selected: page.choice === "now"
                onClicked: page.choice = "now"
            }
            SailNavChoiceRow {
                text: appInfo.localized("cmf_ui_42")
                selected: page.choice === "specific"
                onClicked: page.choice = "specific"
            }
            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                spacing: Theme.paddingSmall
                visible: page.choice === "specific"
                SailNavAction {
                    width: (parent.width - parent.spacing) / 2
                    primary: false
                    text: Qt.formatDate(page.chosen, "ddd d MMM")
                    onClicked: page.chooseDate()
                }
                SailNavAction {
                    width: (parent.width - parent.spacing) / 2
                    primary: false
                    text: Qt.formatTime(page.chosen, "hh:mm")
                    onClicked: page.chooseTime()
                }
            }
            SailNavChoiceRow {
                text: appInfo.localized("cmf_ui_41")
                selected: page.choice === "any"
                onClicked: page.choice = "any"
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: "Uses local time and recorded opening hours."
                color: Style.muted(page.dark)
                font.pixelSize: Style.detailSize()
                wrapMode: Text.Wrap
            }
            Item { width: 1; height: Theme.paddingLarge }
        }
    }
}
