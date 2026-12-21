import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
Dialog {
    id:page
    property double epoch:-1
    property date chosen:new Date(epoch>0?epoch:Date.now())
    property int choice:epoch>0?2:epoch===0?1:0
    readonly property double selectedEpoch:choice===0?-1:choice===1?0:chosen.getTime()
    readonly property bool dark:Theme.colorScheme===Theme.LightOnDark
    palette.primaryColor:Style.ink(dark)
    palette.secondaryColor:Style.muted(dark)
    palette.highlightColor:Style.accent(dark)
    function chooseDate() {
        var d=pageStack.push(datePicker,{date:chosen})
        d.accepted.connect(function(){var v=new Date(d.date);v.setHours(chosen.getHours(),chosen.getMinutes(),0,0);chosen=v;choice=2})
    }
    function chooseTime() {
        var d=pageStack.push(timePicker,{hour:chosen.getHours(),minute:chosen.getMinutes()})
        d.accepted.connect(function(){var v=new Date(chosen.getTime());v.setHours(d.hour,d.minute,0,0);chosen=v;choice=2})
    }
    Component { id:datePicker; DatePickerDialog {} }
    Component { id:timePicker; TimePickerDialog {} }
    SilicaFlickable { anchors.fill:parent; contentHeight:content.height; clip:true
        Column { id:content; width:parent.width; spacing:Theme.paddingMedium
            DialogHeader { acceptText:appInfo.localized("cmf_ui_17") }
            SailNavHeader { title:appInfo.localized("cmf_ui_40") }
            Repeater {
                model:[appInfo.localized("cmf_ui_41"),appInfo.localized("cmf_ui_38"),appInfo.localized("cmf_ui_42")]
                SailNavChoiceRow {
                    text: modelData
                    selected: page.choice === index
                    onClicked: page.choice = index
                }
            }
            Row { x:Theme.horizontalPageMargin; width:parent.width-2*x; spacing:Theme.paddingSmall; visible:page.choice===2
                SailNavAction { width:(parent.width-parent.spacing)/2; primary:false; text:Qt.formatDate(page.chosen,"ddd d MMM"); onClicked:page.chooseDate() }
                SailNavAction { width:(parent.width-parent.spacing)/2; primary:false; text:Qt.formatTime(page.chosen,"hh:mm"); onClicked:page.chooseTime() }
            }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; text:"Uses local time and recorded opening hours."; color:Style.muted(page.dark); font.pixelSize:Theme.fontSizeSmall; wrapMode:Text.Wrap }
            Item { width:1;height:Theme.paddingLarge }
        }
    }
}
