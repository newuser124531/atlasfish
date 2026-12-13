// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

.import "notices.js" as Toast
.import app.atlasfish 1.0 as CoMaps

function busy(status) {
    return status === CoMaps.CountriesModel.Downloading || status === CoMaps.CountriesModel.InQueue
           || status === CoMaps.CountriesModel.Applying
}

function toggle(pageStack, map, country) {
    var countryId = country.countryId
    if (busy(country.status))
        map.cancelMap(countryId)
    else
        start(pageStack, function() { map.downloadMap(countryId) })
}

// Honors the Mobile Internet setting on cellular connections, asking first when set to.
function start(pageStack, action) {
    switch (appSettings.downloadPermission()) {
    case CoMaps.AppSettings.DownloadAllowed:
        appSettings.confirmDownload()
        action()
        break
    case CoMaps.AppSettings.DownloadAsk:
        pageStack.push(Qt.resolvedUrl("MessageDialog.qml"), {
            title: appInfo.localized("download_over_mobile_header"),
            message: appInfo.localized("download_over_mobile_message"),
            acceptText: appInfo.localized("download"),
            acceptAction: function() {
                appSettings.confirmDownload()
                action()
            }
        })
        break
    default:
        Toast.show(appInfo.localized("mobile_data_downloads_off"))
    }
}
