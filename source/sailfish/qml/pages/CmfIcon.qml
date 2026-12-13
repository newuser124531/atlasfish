import QtQuick 2.6
import Sailfish.Silica 1.0
// Explicit static palette variants prevent disappearing icons caused by dynamic theme tinting.
Image {
    id: image
    property string name: ""
    property bool selected: false
    property bool dark: Theme.colorScheme===Theme.LightOnDark
    width: Theme.iconSizeMedium
    height: width
    source: name ? Qt.resolvedUrl("cmf-icons/"+name+(selected?"-selected":"")+(dark?"-dark":"-light")+".png") : ""
    fillMode: Image.PreserveAspectFit
    smooth: true
    asynchronous: false
    cache: true
    mipmap: true
}
