import QtQuick 2.6
import Sailfish.Silica 1.0

Column {
    width: parent.width
    spacing: Theme.paddingSmall
    BusyIndicator {
        anchors.horizontalCenter: parent.horizontalCenter
        size: BusyIndicatorSize.Small
        running: mangrove.busy
        visible: running
    }
    ReviewLabel {
        text: mangrove.message ? appInfo.localized(mangrove.message) +
                                 (mangrove.storageError ? " (" + mangrove.storageError + ")" : "") :
              mangrove.automatic && !mangrove.online ? appInfo.localized("rv_disconnected") : ""
        color: Theme.highlightColor
    }
    SailNavAction {
        width: parent.width
        visible: mangrove.waiting
        text: appInfo.localized("cancel")
        onClicked: mangrove.cancel()
    }
}
