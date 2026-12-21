// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import app.atlasfish 1.0

// While planning a route: back and the router types at the top, as on iOS. The RoutePanel below has the rest.
Item {
    id: bar

    // MapItem.routing; the uncreatable C++ type can't be a property type in Qt 5.6.
    property QtObject routing
    // Clears the camera notch in portrait, like the Silica PageHeader does.
    property real topInset

    anchors.top: parent.top
    height: topInset + Theme.itemSizeMedium

    // The background of MapPanel.
    Rectangle {
        anchors.fill: parent
        color: Theme.overlayBackgroundColor
    }
    PanelBackground {
        anchors.fill: parent
    }

    IconButton {
        id: backButton
        x: Theme.paddingMedium
        anchors.verticalCenter: routerBar.verticalCenter
        icon.source: "image://theme/icon-m-back"
        Accessible.name: appInfo.localized("close")
        onClicked: routing.close()
    }

    ModeBar {
        id: routerBar
        anchors {
            left: backButton.right
            leftMargin: Theme.paddingMedium
            right: parent.right
            rightMargin: Theme.horizontalPageMargin
        }
        y: topInset + (Theme.itemSizeMedium - height) / 2
        // The map mode symbols of the layers panel, so a mode looks the same in both.
        modes: [
            { value: Routing.Vehicle, icon: "ios/driving.svg" },
            { value: Routing.Pedestrian, icon: "ios/walking.svg" },
            { value: Routing.Transit, icon: "ios/publictransport.svg" },
            { value: Routing.Bicycle, icon: "ios/cycling.svg" },
            { value: Routing.Ruler, icon: "routing/ic_ruler_route.svg" }
        ]
        selected: routing.modeSelected ? routing.routerType : -1
        onPicked: routing.setRouterType(value)
    }
}
