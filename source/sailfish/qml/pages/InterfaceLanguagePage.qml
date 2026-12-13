import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as Style
Page {
    id:page
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    allowedOrientations:Orientation.All
    Rectangle { anchors.fill:parent;z:-1;color:Style.surface(Theme.colorScheme===Theme.LightOnDark) }
    SilicaFlickable {
        anchors.fill:parent;contentHeight:content.height;clip:true
        Column {
            id:content;width:parent.width;spacing:Theme.paddingSmall
            SailNavHeader {title:appInfo.localized("cmf_ui_75")}
            Label {x:Theme.horizontalPageMargin;width:parent.width-2*x;text:appInfo.localized("cmf_ui_77");color:Style.muted(Theme.colorScheme===Theme.LightOnDark);wrapMode:Text.Wrap;font.pixelSize:Theme.fontSizeSmall}
            Repeater {
                model:[{code:"",name:appInfo.localized("cmf_ui_76")},
                    {"code":"en","name":"English"},
                    {"code":"ar","name":"العربية"},
                    {"code":"eu","name":"Euskara"},
                    {"code":"bn","name":"বাংলা"},
                    {"code":"bg","name":"Български"},
                    {"code":"ca","name":"Català"},
                    {"code":"zh-Hans","name":"普通话（简体）"},
                    {"code":"zh-Hant","name":"國語（繁體・台灣）"},
                    {"code":"zh-HK","name":"中文（繁體・香港）"},
                    {"code":"yue","name":"粵語"},
                    {"code":"hr","name":"Hrvatski"},
                    {"code":"cs","name":"Čeština"},
                    {"code":"da","name":"Dansk"},
                    {"code":"nl","name":"Nederlands"},
                    {"code":"et","name":"Eesti"},
                    {"code":"fi","name":"Suomi"},
                    {"code":"fr","name":"Français"},
                    {"code":"gl","name":"Galego"},
                    {"code":"de","name":"Deutsch"},
                    {"code":"el","name":"Ελληνικά"},
                    {"code":"he","name":"עברית"},
                    {"code":"hi","name":"हिन्दी"},
                    {"code":"hu","name":"Magyar"},
                    {"code":"id","name":"Bahasa Indonesia"},
                    {"code":"it","name":"Italiano"},
                    {"code":"ja","name":"日本語"},
                    {"code":"ko","name":"한국어"},
                    {"code":"lv","name":"Latviešu"},
                    {"code":"lt","name":"Lietuvių"},
                    {"code":"ms","name":"Bahasa Melayu"},
                    {"code":"nb","name":"Norsk bokmål"},
                    {"code":"fa","name":"فارسی"},
                    {"code":"pl","name":"Polski"},
                    {"code":"pt","name":"Português"},
                    {"code":"ro","name":"Română"},
                    {"code":"ru","name":"Русский"},
                    {"code":"sr","name":"Српски"},
                    {"code":"sk","name":"Slovenčina"},
                    {"code":"sl","name":"Slovenščina"},
                    {"code":"es","name":"Español"},
                    {"code":"sw","name":"Kiswahili"},
                    {"code":"sv","name":"Svenska"},
                    {"code":"th","name":"ไทย"},
                    {"code":"tr","name":"Türkçe"},
                    {"code":"uk","name":"Українська"},
                    {"code":"ur","name":"اردو"},
                    {"code":"vi","name":"Tiếng Việt"}]
                BackgroundItem {
                    width:content.width;height:Theme.itemSizeMedium
                    onClicked:appSettings.interfaceLanguage=modelData.code
                    Rectangle {id:radio;x:Theme.horizontalPageMargin;anchors.verticalCenter:parent.verticalCenter;width:Theme.iconSizeMedium;height:width;radius:width/2;color:"transparent";border.width:2;border.color:appSettings.interfaceLanguage===modelData.code?Style.accent(Theme.colorScheme===Theme.LightOnDark):Style.muted(Theme.colorScheme===Theme.LightOnDark)
                        Rectangle {anchors.centerIn:parent;width:parent.width*0.55;height:width;radius:width/2;visible:appSettings.interfaceLanguage===modelData.code;color:Style.accent(Theme.colorScheme===Theme.LightOnDark)}
                    }
                    Label {anchors.left:radio.right;anchors.leftMargin:Theme.paddingMedium;anchors.right:parent.right;anchors.rightMargin:Theme.horizontalPageMargin;anchors.verticalCenter:parent.verticalCenter;text:modelData.name;wrapMode:Text.Wrap;color:Style.ink(Theme.colorScheme===Theme.LightOnDark);font.pixelSize:Theme.fontSizeMedium}
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
