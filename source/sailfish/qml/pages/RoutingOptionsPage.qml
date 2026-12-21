// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0
import "SailNavStyle.js" as SailNav013Theme
import app.atlasfish 1.0

// The roads to avoid, per vehicle like on CoMaps Android.
Page {
    palette.primaryColor: SailNav013Theme.ink(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryColor: SailNav013Theme.muted(Theme.colorScheme===Theme.LightOnDark)
    palette.highlightColor: SailNav013Theme.accent(Theme.colorScheme===Theme.LightOnDark)
    palette.secondaryHighlightColor: SailNav013Theme.accent(Theme.colorScheme===Theme.LightOnDark)

    id: page

    Rectangle { anchors.fill: parent; z: -1; color: SailNav013Theme.surface(Theme.colorScheme === Theme.LightOnDark) }
    property QtObject routing
    property bool persistentDefaults:false
    property bool optimize:false
    property bool initialized:false
    property bool measureOnClose: false
    // The route is rebuilt once on leaving if the options of its router changed.
    property bool initialRouteOptimization
    property int initialAvoidRoads
    // The RouterType whose options are shown, at first those of the current router; transit uses the walking ones.
    property int vehicle: routing.routerType === Routing.Pedestrian || routing.routerType === Routing.Transit
                          ? Routing.Pedestrian
                          : routing.routerType === Routing.Bicycle ? Routing.Bicycle : Routing.Vehicle
    // The Road mask of that vehicle.
    property int avoided

    readonly property var vehicles: [Routing.Vehicle, Routing.Pedestrian, Routing.Bicycle]

    function refresh() {
        if(persistentDefaults)avoided=routing.avoidedRoads(vehicle)
        else if(!initialized)avoided=routing.journeyAvoidRoads
    }

    allowedOrientations: Orientation.All
    onVehicleChanged: refresh()
    Component.onCompleted: {
        initialAvoidRoads = routing.avoidRoads
        initialRouteOptimization = routing.routeOptimization
        optimize=persistentDefaults?routing.routeOptimization:routing.journeyOptimization
        // The ComboBox doesn't follow a binding of its index made before its menu existed.
        vehicleBox.currentIndex = vehicles.indexOf(vehicle)
        refresh()
        initialized=true
    }
    onStatusChanged: {
        if(status===PageStatus.Deactivating&&initialized){
            if (measureOnClose) routing.setRouterType(Routing.Ruler)
            else if(persistentDefaults)routing.applyOptions(initialAvoidRoads,initialRouteOptimization)
            else routing.applyJourneyOptions(avoided,optimize)
        }
    }

    Connections {
        target: routing
        onOptionsChanged: page.refresh()
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height

        PullDownMenu {
            visible: !page.persistentDefaults && routing.active && !routing.navigating
                     && (!routing.modeSelected || routing.routerType !== Routing.Ruler)
            MenuItem {
                text: appInfo.localized("cmf_ui_85")
                onClicked: {
                    page.measureOnClose = true
                    pageStack.pop()
                }
            }
        }

        Column {
            id: column
            width: parent.width

            SailNavHeader {
                title: appInfo.localized("routing_options_title")
            }
            ComboBox {
                id: vehicleBox
                visible:page.persistentDefaults
                label: appInfo.localized("routing_options_title")
                menu: ContextMenu {
                    onActivated: page.vehicle = page.vehicles[index]
                    MenuItem { text: appInfo.localized("vehicle") }
                    MenuItem { text: appInfo.localized("pedestrian") }
                    MenuItem { text: appInfo.localized("bicycle") }
                }
            }
            // In the order of the Android options.
            Repeater {
                model: page.vehicle === Routing.Vehicle
                       ? [{ road: Routing.Ferry, text: "avoid_ferry" },
                          { road: Routing.Dirty, text: "avoid_unpaved" },
                          { road: Routing.Paved, text: "avoid_paved" },
                          { road: Routing.Motorway, text: "avoid_motorways" },
                          { road: Routing.Toll, text: "avoid_tolls" }]
                       : [{ road: Routing.Ferry, text: "avoid_ferry" },
                          { road: Routing.Dirty, text: "avoid_unpaved" },
                          { road: Routing.Paved, text: "avoid_paved" },
                          { road: Routing.Steps, text: "avoid_steps" }]

                TextSwitch {
                    text: appInfo.localized(modelData.text)
                    automaticCheck: false
                    checked: (page.avoided & modelData.road) !== 0
                    onClicked: { if(page.persistentDefaults)routing.setRoadAvoided(page.vehicle,modelData.road,!checked);else{var m=page.avoided;if(checked)m &= ~modelData.road;else {if(modelData.road===Routing.Dirty)m &= ~Routing.Paved;if(modelData.road===Routing.Paved)m &= ~Routing.Dirty;m |= modelData.road}page.avoided=m} }
                }
            }
            SailNavSectionHeader {
                text: "Waypoint ordering"
            }
            TextSwitch {
                text: "Optimise intermediate stops"
                checked:page.optimize
                automaticCheck:false
                onClicked:{page.optimize=!page.optimize;if(page.persistentDefaults)routing.routeOptimization=page.optimize}
            }
        }
    }
}
