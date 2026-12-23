import QtQuick 2.6
import Sailfish.Silica 1.0
import app.atlasfish 1.0
import "notices.js" as Toast

MapPanel {
    id: panel
    property QtObject mapItem
    title: appInfo.localized("cmf_ui_59")
    closesOnPressOutside: true
    swipeable: true
    onSwipedAway: open = false

    Grid {
        x:Theme.horizontalPageMargin; width:parent.width-2*x; columns:2; spacing:Theme.paddingSmall
        Repeater {
            model:[{mode:MapItem.Walking,name:"Walking",icon:"walk"},{mode:MapItem.Cycling,name:"Cycling",icon:"bike"},{mode:MapItem.Driving,name:"Driving",icon:"car"},{mode:MapItem.PublicTransport,name:"Public transport",icon:"train"}]
            SailNavAction { width:(parent.width-parent.spacing)/2; primary:panel.mapItem.mapMode===modelData.mode; text:modelData.name; onClicked:panel.mapItem.mapMode=modelData.mode }
        }
    }
    Column {
        width: parent.width

        TextSwitch {
            text: appInfo.localized("mode_option_transitlines")
            visible: panel.mapItem.mapMode === MapItem.PublicTransport
            automaticCheck: false
            checked: (panel.mapItem.enabledLayers & (1 << MapItem.TransitLines)) !== 0
            onClicked: panel.mapItem.setLayerEnabled(MapItem.TransitLines, !checked)
        }

        Repeater {
            model: [
                { layer: MapItem.Outdoor, text: "layers_option_outdoor" },
                { layer: MapItem.ContourLines, text: "layers_option_contour-lines" },
                { layer: MapItem.Buildings3d, text: "layers_option_buildings-3d" }
            ]

            TextSwitch {
                text: appInfo.localized(modelData.text)
                automaticCheck: false
                checked: (panel.mapItem.enabledLayers & (1 << modelData.layer)) !== 0
                onClicked: {
                    var enable = !checked
                    panel.mapItem.setLayerEnabled(modelData.layer, enable)
                    if (enable && modelData.layer === MapItem.ContourLines && panel.mapItem.isolinesNeedZoom())
                        Toast.show(appInfo.localized("isolines_toast_zooms_1_10"))
                }
            }
        }
    }
}
