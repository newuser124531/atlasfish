import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
Page {
    palette.primaryColor: Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor: Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor: Style.accent(Theme.colorScheme===Theme.LightOnDark)

    id:page
    property QtObject planner
    property bool advanced:false
    property string message:""
    readonly property bool dark:Theme.colorScheme===Theme.LightOnDark
    Rectangle {anchors.fill:parent;z:-1;color:Style.surface(page.dark)}
    SilicaFlickable {anchors.fill:parent;contentHeight:content.height;clip:true
        Column {id:content;width:parent.width;spacing:Theme.paddingMedium
            SailNavHeader {title:appInfo.localized("cmf_ui_62")}
            ComboBox {width:parent.width;label:appInfo.localized("cmf_ui_63");currentIndex:planner.preferredProvider==="HERE"?1:0;enabled:!planner.busy
                menu:ContextMenu {MenuItem{text:"Transitous";onClicked:planner.setPreferredProvider("Transitous")}MenuItem{text:"HERE";onClicked:planner.setPreferredProvider("HERE")}}
            }
            TextSwitch {width:parent.width;text:appInfo.localized("cmf_live_updates");description:appInfo.localized("cmf_live_updates_detail");checked:planner.liveJourneyUpdates;onClicked:planner.liveJourneyUpdates=checked}
            SailNavSettingItem {title:"HERE credentials";detail:page.advanced?"Hide":"Configure";onClicked:page.advanced=!page.advanced}
            Column {width:parent.width;visible:page.advanced;spacing:Theme.paddingSmall
                SailNavSectionHeader{text:"HERE"}
                TextSwitch {width:parent.width;text:"Enable HERE";description:"Requires a compatible HERE plan. Charges may apply.";checked:planner.hereAllowed;enabled:!planner.busy;onClicked:planner.setHereAllowed(checked)}
                TextField{id:key;width:parent.width;label:"HERE API key";placeholderText:planner.hasHereKey?"Saved securely":"Enter key";echoMode:TextInput.Password;inputMethodHints:Qt.ImhHiddenText|Qt.ImhNoPredictiveText|Qt.ImhNoAutoUppercase;enabled:!planner.busy}
                Row {x:Theme.horizontalPageMargin;width:parent.width-2*x;spacing:Theme.paddingSmall
                    SailNavAction {width:(parent.width-parent.spacing)/2;text:"Save key";enabled:!planner.busy&&!planner.credentialBusy&&key.text.trim()!=="";onClicked:{if(planner.storeHereKey(key.text)){key.text="";page.message=""}else page.message="Could not save key. Try again."}}
                    SailNavAction {width:(parent.width-parent.spacing)/2;primary:false;text:"Forget key";enabled:!planner.busy&&!planner.credentialBusy;onClicked:{planner.forgetHereKey();key.text="";page.message=""}}
                }

                Label {x:Theme.horizontalPageMargin;width:parent.width-2*x;visible:!!planner.credentialMessage;text:planner.credentialMessage;wrapMode:Text.Wrap;color:Style.muted(page.dark);font.pixelSize:Theme.fontSizeSmall}
            }
            Label {x:Theme.horizontalPageMargin;width:parent.width-2*x;visible:!!page.message;wrapMode:Text.Wrap;color:Style.gold(page.dark);text:page.message}
            Item{width:1;height:Theme.paddingLarge}
        }
        VerticalScrollDecorator{}
    }
}
