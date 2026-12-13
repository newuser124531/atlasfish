import QtQuick 2.6
import Sailfish.Silica 1.0
import "clipboard.js" as ClipboardHelper
import "SailNavStyle.js" as Style
Page {
    palette.primaryColor:Style.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor:Style.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor:Style.accent(Theme.colorScheme===Theme.LightOnDark)
    id:page
    property string heading:appInfo.localized("cmf_ui_45")
    property string payload:""
    property string message:""
    allowedOrientations:Orientation.All
    Rectangle { anchors.fill:parent; color:Style.surface(Theme.colorScheme===Theme.LightOnDark) }
    SilicaFlickable {
        anchors.fill:parent; contentHeight:content.height
        Column {
            id:content; width:parent.width; spacing:Theme.paddingMedium
            SailNavHeader { title:page.heading }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; text:"Review before sharing. The following text includes location or journey information."; font.pixelSize:Theme.fontSizeSmall; wrapMode:Text.Wrap; color:Style.muted(Theme.colorScheme===Theme.LightOnDark) }
            SailNavAction { x:Theme.horizontalPageMargin; width:parent.width-2*x; text:"Copy to clipboard"; enabled:!!page.payload; onClicked:{ClipboardHelper.copy(page.payload);page.message="Copied. Paste into your preferred messaging app."} }
            SailNavAction { primary:false; x:Theme.horizontalPageMargin; width:parent.width-2*x; text:"Compose email"; enabled:!!page.payload; onClicked:Qt.openUrlExternally("mailto:?subject="+encodeURIComponent(page.heading)+"&body="+encodeURIComponent(page.payload)) }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; text:page.message; visible:!!text; wrapMode:Text.Wrap }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; text:page.payload; wrapMode:Text.Wrap; textFormat:Text.PlainText; color:Style.ink(Theme.colorScheme===Theme.LightOnDark) }
        }
        VerticalScrollDecorator {}
    }
}
