"""Exercise production controllers with in-memory transports. Never use a network or a device key."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile
from xml.sax.saxutils import escape
from qt_sdk import qt_flags

kit = Path(__file__).resolve().parents[1]
src = kit / 'source'
sf = src / 'sailfish'
# Qt 5.6 only forward-declares the vector returned by QString::toUcs4().
# A newer host SDK can hide the missing include through a transitive header.
for unit in sf.glob('*.cpp'):
    body = unit.read_text()
    if '.toUcs4()' in body:
        assert '#include <QVector>' in body, unit
qt = subprocess.check_output(['pkg-config', '--variable=host_bins', 'Qt5Core'], text=True).strip()
moc = os.environ.get('ATLASFISH_MOC', str(Path(qt)/'moc') if qt else 'moc')
with tempfile.TemporaryDirectory(prefix='atlasfish-reviews-') as name:
    work = Path(name)
    output = work/'moc_reviews.cpp'
    subprocess.run([moc, str(sf/'review_controller.hpp'), '-o', str(output)], check=True)
    subprocess.run([moc, str(sf/'desktop_activation.hpp'), '-o', str(work/'moc_activation.cpp')], check=True)
    # Exercise the production storage methods with the same insert-only
    # Secrets requests used by the HERE credential tests.
    stub = (kit/'tests/here_credentials_fixture.cpp').read_text().split('QString TransitSettingsFile()', 1)[0]
    api = (sf/'review_api.cpp').read_text()
    slots = api[api.index('constexpr char kSecretSlot'):api.index('class NativeServices')]
    methods = api[api.index('  void secret(SecretOp'):api.index('\n};\n}\nServices * createServices')]
    methods = methods.replace('&Request::statusChanged', '&QObject::objectNameChanged').replace(' override', '')
    unit = work/'review_secrets.cpp'
    unit.write_text(stub + (kit/'tests/review_secrets_fixture.cpp').read_text()
                    .replace('@SLOT@', slots).replace('@METHODS@', methods))
    subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror','-fPIC','-I'+str(src),
                    str(unit),*qt_flags('Qt5Core'),'-o',str(work/'review_secrets')],check=True)
    subprocess.run([str(work/'review_secrets')],cwd=name,check=True,timeout=10,
                   env=dict(os.environ, XDG_CONFIG_HOME=name))
    osm = (sf/'osm_account.cpp').read_text()
    slots = osm[osm.index('constexpr char kOsmSecretSlot'):osm.index('// This opaque binding')]
    put = osm[osm.index('void OsmAccount::LoadToken'):osm.index('QString OsmAccount::userName')]
    remove = osm[osm.index('void OsmAccount::logout'):osm.index('void OsmAccount::LoadProfile')]
    methods = (put + remove).replace('&Request::statusChanged', '&QObject::objectNameChanged')
    unit = work/'osm_secrets.cpp'
    unit.write_text(stub + (kit/'tests/osm_secrets_fixture.cpp').read_text()
                    .replace('@OSM_SLOTS@', slots).replace('@OSM_METHODS@', methods))
    subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror','-fPIC','-I'+str(src),
                    str(unit),*qt_flags('Qt5Core'),'-o',str(work/'osm_secrets')],check=True)
    subprocess.run([str(work/'osm_secrets')],cwd=name,check=True,timeout=10,
                   env=dict(os.environ, XDG_CONFIG_HOME=name))
    binary = work/'reviews'
    subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror','-fPIC','-I'+str(src),
                    str(sf/'review_store.cpp'),str(sf/'review_controller.cpp'),str(output),
                    str(kit/'tests/mangrove_fixture.cpp'),*qt_flags('Qt5Core'),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],cwd=name,check=True,timeout=35)
    if shutil.which('dbus-run-session') and shutil.which('dbus-daemon'):
        routing = (sf/'url_handler.cpp').read_text()
        start = routing.index('bool ForwardAccountCallback')
        forward = routing[start:routing.index('DesktopActivation::DesktopActivation', start)]
        unit = work/'callback.cpp'
        unit.write_text('''
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QUrl>
#include <cstdio>

constexpr char kService[] = "app.atlasfish.atlasfish";
constexpr char kPath[] = "/app/atlasfish/atlasfish";
class Receiver : public QObject {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "app.atlasfish.atlasfish")
public slots:
  void openUrl(QStringList const & urls) {
    if (urls.size() != 1) return;
    std::puts(urls.first().toUtf8().constData());
    std::fflush(stdout);
  }
};
''' + forward + '''
int main(int argc, char ** argv) {
  if (argc != 2 || QByteArray(argv[1]) != "--receive")
    return ForwardAccountCallback(argc, argv) ? 0 : 1;
  QCoreApplication app(argc, argv);
  Receiver receiver;
  auto bus = QDBusConnection::sessionBus();
  if (!bus.registerObject(kPath, &receiver, QDBusConnection::ExportAllSlots) ||
      !bus.registerService(kService)) return 2;
  std::puts("ready");
  std::fflush(stdout);
  return app.exec();
}
#include "callback.moc"
''')
        subprocess.run([moc, str(unit), '-o', str(work/'callback.moc')], check=True)
        binary = work/'callback'
        subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', '-fPIC',
                        str(unit), *qt_flags('Qt5DBus'), '-o', str(binary)], check=True)
        bus_config = work/'dbus.conf'
        bus_config.write_text(f'''<busconfig>
  <type>session</type>
  <listen>unix:path={escape(str(work/'bus'))}</listen>
  <auth>EXTERNAL</auth>
  <policy context="default">
    <allow own="*"/>
    <allow send_destination="*"/>
    <allow receive_sender="*"/>
  </policy>
</busconfig>
''')
        if os.environ.get('ATLASFISH_SKIP_DBUS_SESSION') == '1':
            print('Compiled the account callback test. Private D-Bus runtime check skipped.')
        else:
            subprocess.run(['dbus-run-session', '--config-file='+str(bus_config), '--', sys.executable, '-c', '''
import subprocess
import sys

binary = sys.argv[1]
routes = ['atlasfish://oauth2/osm/callback?code=fixture%2Bvalue&state=test',
          'atlasfish://oauth2/mangrove/callback#session_token=fixture%2Fvalue&state=test']
assert subprocess.run([binary, routes[0]], timeout=5).returncode == 1
receiver = subprocess.Popen([binary, '--receive'], stdout=subprocess.PIPE, text=True)
try:
    assert receiver.stdout.readline().strip() == 'ready'
    assert subprocess.run([binary, 'geo:51,0'], timeout=5).returncode == 1
    for route in routes:
        subprocess.run([binary, route], check=True, timeout=5)
        assert receiver.stdout.readline().strip() == route
finally:
    receiver.terminate()
    receiver.wait(timeout=5)
''', str(binary)], check=True, timeout=25)
    indexer = src/'libs/indexer'
    reader = (indexer/'reviews_serdes.hpp').read_text()
    loader = (indexer/'reviews_loader.cpp').read_text()
    fixture = (kit/'tests/ratings_fixture.cpp').read_text()
    first = reader.index('struct RatingStats')
    fixture = fixture.replace('@RATING_STATS@',reader[first:reader.index('class Deserializer',first)])
    first = reader.index('while (source.Size() > 0)',first)
    fixture = fixture.replace('@DECODE_ROWS@',reader[first:reader.index('\n    }',first)])
    first = loader.index('RatingStats Loader::GetRatingStats')
    fixture = fixture.replace('@GET_RATING_STATS@',loader[first:loader.index('\n}',first)+2])
    unit = work/'ratings.cpp'
    unit.write_text(fixture)
    subprocess.run(['c++','-std=c++20','-Wall','-Wextra','-Werror',str(unit),'-o',str(work/'ratings')],check=True)
    subprocess.run([str(work/'ratings')],check=True)
for file in sf.glob('review_*.cpp'):
    body = file.read_text()
    for banned in ['qDebug(', 'LOG(', 'ignoreSslErrors', 'qWarning(', 'OsmAccount', 'GetCurrentPosition']:
        assert banned not in body, file
url = (sf/'url_handler.cpp').read_text()
assert url.index('oauth2CodeReceived(candidate)') < url.index('controller->callback(candidate)') < url.index('urls.append(candidate)')
desktop = (sf/'comaps.desktop.in').read_text()
assert 'X-DBusActivatable=true' in desktop and 'X-Nemo-Single-Instance=no' in desktop
assert 'Exec=@APP_NAME@\n' in desktop and 'ExecDBus=@APP_NAME@\n' in desktop
assert 'if (!dbusInbox.Claim())' in (sf/'app.cpp').read_text()
app = (sf/'app.cpp').read_text()
assert app.index('ForwardAccountCallback(argc, argv)') < app.index('SailfishApp::application(argc, argv)')
assert 'bus.registerService(kService)' in url
activation = (sf/'desktop_activation.hpp').read_text()
assert 'Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Application")' in activation
assert 'desktop_activation.hpp' in (sf/'CMakeLists.txt').read_text()
assert 'Q_OBJECT' not in url and 'url_handler.moc' not in url
assert 'map/framework.hpp' not in activation
assert 'QDBusConnection::ExportAdaptors' in url and 'QDBusConnection::ExportScriptableSlots' in url
assert 'void DesktopActivation::Open(QStringList const & uris, QVariantMap const &)' in url
assert 'm_inbox.openUrl(uris);' in url

osm = (sf/'osm_account.cpp').read_text()
api = (sf/'review_api.cpp').read_text()
assert 'url.hasFragment()' in osm
assert 'if (reviews) scopes += QStringLiteral(" openid")' in osm
assert 'code_challenge_method' in osm and 'code_verifier' in osm
assert 'access_token' not in api and 'id_token' not in (sf/'osm_account.hpp').read_text()
assert 'if (fresh != current)' in osm and 'cmf_link_mismatch' in osm
assert 'idToken == token' in osm and 'verifyExistingEditor(token, idToken)' in osm
assert 'Call::Exchange: endpoint = QByteArray(kSigner) + "/auth/osm-id-token"' in api
assert 'OwnerOnlyMode' in api and 'ManualRedirectPolicy' in api
assert 'osmAccount.setReviewController(&reviews)' in (sf/'app.cpp').read_text()
account = (sf/'qml/pages/OsmAccountPage.qml').read_text()
assert 'cmf_link_consent' in account and 'osmAccount.loginInBrowser()' in account
assert 'https://signer.mangrove.reviews/mapcomplete' in account
assert 'm_reviews->resumeSaved(interactive)' in osm and 'm_reviews->beginLink()' in osm
assert 'Result::SecretAlreadyExistsError' in osm
for page in ('ReviewEditor','MyReviewsPage'):
    assert 'OsmAccountPage.qml' in (sf/('qml/pages/'+page+'.qml')).read_text()
for page in (sf/'qml').rglob('*.qml'):
    contents = page.read_text()
    # An unresolved theme URL still reserves space in the pill.
    assert 'image://theme/icon-m-list"' not in contents, page
    assert 'id_token' not in contents and 'session_token' not in contents
    assert 'ReviewLoginPage.qml' not in contents and 'ReviewMode {' not in contents
    assert 'mangrove.automatic' not in contents and 'mangrove.login()' not in contents
assert 'write_api write_notes' in (sf/'osm_account.cpp').read_text()
assert 'uploadChanges()' in (sf/'osm_account.cpp').read_text()
place_panel = (sf/'qml/pages/PlacePagePanel.qml').read_text()
assert 'reviewApp' not in place_panel
assert 'icon: "image://theme/icon-m-events"' in place_panel
assert 'GetReviewEditorUrl' not in (sf/'place_page.cpp').read_text()
assert 'info.IsMyPosition()' in (sf/'place_page.cpp').read_text()
assert 'info.IsBookmark()' in (sf/'place_page.cpp').read_text()
ranker = (src/'libs/search/ranker.cpp').read_text()
assert ranker.index('!m_params.m_acceptResult(result)') < ranker.index('if (m_emitter.AddResult(std::move(result)))')
assert ranker.index('!m_params.m_acceptResult(result)') < ranker.index('CompleteResult(rankerResult, result, m_params')
assert ranker.index('!hasCachedRating(center)') < ranker.index('m_ranker.GetBestMatchName(*ft, name)')
model = (sf/'search_model.cpp').read_text()
assert 'loader->GetRatingStats(' in model and 'GetReviews(' not in model
assert 'm_hasCachedRating' in model and 'm_hasCachedRating' in (src/'libs/map/search_api.cpp').read_text()
for page in ['SearchPage','MapSearchResults']:
    assert 'model.ratingLabel' in (sf/('qml/pages/'+page+'.qml')).read_text()
for page in ['SearchPage','MapPage']:
    view = (sf/('qml/pages/'+page+'.qml')).read_text()
    assert view.count('SearchFilterBar {') == 1 and 'OpeningFilterPage.qml' not in view
bar = (sf/'qml/pages/SearchFilterBar.qml').read_text()
assert bar.count('RatingFilter {') == 1 and bar.count('OpeningFilterPage.qml') == 1
assert 'sourceModel: bar.sourceModel' in bar
assert 'bar.mapMode ? "list" : "cmf_ui_96"' in bar
assert 'bar.mapMode ? "image://theme/icon-m-events" : "image://theme/icon-m-location"' in bar
assert 'Accessible.name: bar.mapMode ? text : appInfo.localized("search_show_on_map")' in bar
assert 'onSwitchView: page.openSearch()' in (sf/'qml/pages/MapPage.qml').read_text()
assert 'onSwitchView: page.showOnMap()' in (sf/'qml/pages/SearchPage.qml').read_text()
pill = (sf/'qml/pages/SailNavPill.qml').read_text()
hours = (sf/'qml/pages/OpeningFilterPage.qml').read_text()
assert 'Text.NoWrap' in pill and 'maximumLineCount: 1' in pill
assert 'Flickable.HorizontalFlick' in bar and 'dialog.accepted.connect' in bar
assert 'property string choice: epoch > 0 ? "specific" : "now"' in hours
assert 'choice === "now" ? 0 : choice === "specific" ? chosen.getTime() : -1' in hours
print('Native review state, mocked signer, publication, map and OSM boundaries passed.')
