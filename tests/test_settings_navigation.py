"""Check the QML entry points and live map hand-off in the packaged settings."""
from pathlib import Path

pages = Path(__file__).resolve().parents[1] / 'source/sailfish/qml/pages'
files = {p.stem: p.read_text() for p in pages.glob('*.qml')}
settings = files['SailNavSettingsPage']
display = files['SettingsPage']
about = files['SailNavAboutPage']
diagnostics = files['DiagnosticsPage']
for name in ('OfflinePacksPage', 'PositioningPage', 'openOfflinePacks', 'setPositioningProvider'):
    assert name not in files and not any(name in content for content in files.values()), name
assert 'cmf_ui_61' not in settings and 'page.open("MapsPage")' in settings
assert 'OfflineBoardsPage.qml' in files['MapPage'] and 'planner.readLocalPack' in files['OfflineBoardsPage']
assert 'OpenStreetMap profile' in display and 'OsmAccountPage.qml' in display
assert 'page.mapItem.onlinePositioning' in display
assert 'DiagnosticsPage.qml' in about and 'mapItem: page.mapItem' in about
assert 'mapItem: page.mapPage.mapItem' in settings and 'mapItem: page.mapPage.mapItem' in files['ExploreToolsPage']
assert 'mapItem: page.mapItem' in display and 'mapItem: page.map' in files['MenuPage']
assert 'appSettings.logging' not in display and 'receiverStatus()' not in about
assert 'ReviewMode' not in settings and 'page.open("MyReviewsPage"' in settings
assert 'label: appInfo.localized("rv_clear")' in diagnostics
assert 'enabled: !mangrove.busy' in diagnostics and 'cacheFeedback.text = appInfo.localized(mangrove.message)' in diagnostics
assert [name for name, body in files.items() if 'mangrove.clearCache()' in body] == ['DiagnosticsPage']
assert '"rv_clear"' not in settings and '"rv_cleared"' not in settings
for key in ('appSettings.logging', 'appSettings.logSize()', 'receiverStatus()', 'GPS receiver',
            'Location quality', 'Local comparison', 'comparePositions(', 'page.stats.beacon', 'page.stats.here'):
    assert key in diagnostics, key
for key in ('loadHereKey(true)', 'storeHereKey(', 'forgetHereKey()', 'setHereAllowed('):
    assert key in files['ProviderSettingsPage'], key
print('Settings, offline departures, credentials and diagnostics entry points passed.')
