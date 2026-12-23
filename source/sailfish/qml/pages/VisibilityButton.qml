// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

import QtQuick 2.6
import Sailfish.Silica 1.0

// Shows the current visibility of a saved list or track.
IconButton {
    property bool shown

    icon.source: shown ? "image://theme/icon-splus-show-password" : "image://theme/icon-splus-hide-password"
    icon.sourceSize: Qt.size(Theme.iconSizeSmallPlus, Theme.iconSizeSmallPlus)
}
