import QtQuick 2.6
import Sailfish.Silica 1.0

ComboBox {
    width: parent.width
    label: appInfo.localized("rv_reviews")
    enabled: !mangrove.busy
    currentIndex: mangrove.automatic ? 1 : 0
    menu: ContextMenu {
        MenuItem { text: appInfo.localized("rv_offline"); onClicked: mangrove.automatic = false }
        MenuItem { text: appInfo.localized("rv_auto"); onClicked: mangrove.automatic = true }
    }
    description: appInfo.localized("rv_privacy")
}
