// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include <QUrl>
#include "sailfish/url_handler.hpp"
#include "sailfish/desktop_activation.hpp"
#include "sailfish/review_controller.hpp"

#include "sailfish/bookmarks_io.hpp"

#include "map/framework.hpp"
#include "map/mwm_url.hpp"

#include "geometry/mercator.hpp"

#include "base/logging.hpp"

#include <QDBusConnection>
#include <QDBusMessage>

#include <utility>

namespace sailfish
{
namespace
{
char constexpr kService[] = SAILFISH_DBUS_SERVICE;
char constexpr kPath[] = SAILFISH_DBUS_PATH;
// SEARCH_IN_VIEWPORT_ZOOM on Android.
int constexpr kLinkZoom = 16;

QString ApplicationObjectPath()
{
  return QString::fromLatin1(kService).replace(QLatin1Char('.'), QLatin1Char('/')).prepend(QLatin1Char('/'));
}
}  // namespace

bool ForwardAccountCallback(int argc, char ** argv)
{
  if (argc != 2 || !argv[1]) return false;
  auto const argument = QByteArray(argv[1]);
  if (argument.size() > 8192) return false;
  auto const url = QUrl::fromEncoded(argument, QUrl::StrictMode);
  if (!url.isValid() || url.scheme() != QStringLiteral("atlasfish") || url.authority() != QStringLiteral("oauth2") ||
      (url.path() != QStringLiteral("/osm/callback") && url.path() != QStringLiteral("/mangrove/callback")))
    return false;

  // Use an independent connection so an unsuccessful probe cannot affect
  // the Qt session bus that the primary instance uses after it starts.
  QString const connection = QStringLiteral("atlasfish-account-callback");
  auto const bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, connection);
  auto message = QDBusMessage::createMethodCall(kService, kPath, kService, QStringLiteral("openUrl"));
  message.setAutoStartService(false);
  message << QStringList{QString::fromUtf8(argument)};
  bool const forwarded = bus.isConnected() && bus.call(message, QDBus::Block, 2000).type() == QDBusMessage::ReplyMessage;
  QDBusConnection::disconnectFromBus(connection);
  return forwarded;
}

DesktopActivation::DesktopActivation(DBusInbox & inbox)
  : QDBusAbstractAdaptor(&inbox)
  , m_inbox(inbox)
{}

void DesktopActivation::Activate(QVariantMap const &)
{
  m_inbox.openUrl({});
}

void DesktopActivation::Open(QStringList const & uris, QVariantMap const &)
{
  m_inbox.openUrl(uris);
}

UrlHandler::UrlHandler(Framework & framework, BookmarksIO & bookmarksIO, QObject * parent)
  : QObject(parent)
  , m_framework(framework)
  , m_bookmarksIO(bookmarksIO)
{}

bool DBusInbox::Claim()
{
  auto bus = QDBusConnection::sessionBus();
  new DesktopActivation(*this);
  if (!bus.registerObject(kPath, this, QDBusConnection::ExportScriptableSlots))
    LOG(LWARNING, ("Can't serve the D-Bus interface: links from other apps won't open"));
  auto const applicationPath = ApplicationObjectPath();
  if (!bus.registerObject(applicationPath, this, QDBusConnection::ExportAdaptors))
    LOG(LWARNING, ("Can't register desktop D-Bus activation"));
  if (bus.registerService(kService))
    return true;
  LOG(LINFO, ("D-Bus service taken by another instance", bus.lastError().message().toStdString()));
  bus.unregisterObject(kPath);
  bus.unregisterObject(applicationPath);
  return false;
}

// static
void DBusInbox::OpenInRunningApp(QStringList const & urls)
{
  auto message = QDBusMessage::createMethodCall(kService, kPath, kService, QStringLiteral("openUrl"));
  message << urls;
  QDBusConnection::sessionBus().call(message);
}

void DBusInbox::SetHandler(UrlHandler & handler)
{
  m_handler = &handler;
  if (!m_queued.isEmpty())
    handler.openUrl(std::exchange(m_queued, {}));
}

void DBusInbox::openUrl(QStringList const & urls)
{
  QStringList accepted;
  for (auto const & url : urls) {
    if (accepted.size() >= 16) break;
    if (url.size() <= 8192 && !url.isEmpty()) accepted.append(url);
  }
  if (m_handler)
    m_handler->openUrl(accepted);
  else
    for (auto const & url : accepted) {
      if (m_queued.size() >= 16) break;
      m_queued.append(url);
    }
}

void DBusInbox::cancelDownloads()
{
  if (m_handler)
    emit m_handler->cancelDownloadsRequested();
}

void DBusInbox::stopTrackRecording()
{
  if (m_handler)
    emit m_handler->stopTrackRecordingRequested();
}

void UrlHandler::openUrl(QStringList const & incoming)
{
  // Handle the private OAuth callback before generic map URL parsing or logging.
  QStringList urls;
  for (auto const & candidate : incoming.mid(0, 16))
  {
    if (candidate.isEmpty() || candidate.size() > 8192) continue;
    QUrl const parsed(candidate, QUrl::StrictMode);
    // Never treat a retired OAuth callback as a generic map URL.
    if (parsed.scheme() == QStringLiteral("comapsfish"))
      continue;
    if (parsed.scheme() == QStringLiteral("atlasfish"))
    {
      if (parsed.isValid() && parsed.authority() == QStringLiteral("oauth2") &&
          parsed.path() == QStringLiteral("/osm/callback"))
        emit oauth2CodeReceived(candidate);
      else if (parsed.isValid() && parsed.authority() == QStringLiteral("oauth2") &&
               parsed.path() == QStringLiteral("/mangrove/callback"))
      {
        if (auto * controller = ReviewController::instance()) controller->callback(candidate);
      }
      continue;
    }
    urls.append(candidate);
  }

  emit activated();
  for (auto const & url : urls)
  {
    // Files don't need the map.
    if (!m_bookmarksIO.OpenFile(url) && m_pending.size() < 16)
      m_pending.append(url);
  }
  processPending();
}

void UrlHandler::processPending()
{
  if (m_pending.isEmpty() || !m_framework.IsDrapeEngineCreated())
    return;
  auto const pending = std::move(m_pending);
  m_pending.clear();
  for (auto const & url : pending)
    Process(url);
}

void UrlHandler::Process(QString const & url)
{
  using UrlType = url_scheme::ParsedMapApi::UrlType;
  auto const type = m_framework.ParseAndSetApiURL(url.toStdString());
  switch (type)
  {
  case UrlType::Map:
    m_framework.ExecuteMapApiRequest();
    emit mapShown();
    break;
  case UrlType::Route:
  {
    auto const data = m_framework.GetParsedRoutingData();
    QVariantList points;
    for (auto const & point : data.m_points)
    {
      auto const ll = mercator::ToLatLon(point.m_org);
      points.append(QVariantMap{{"lat", ll.m_lat}, {"lon", ll.m_lon}, {"name", QString::fromStdString(point.m_name)}});
    }
    emit routeRequested(static_cast<int>(data.m_type), points);
    break;
  }
  case UrlType::Search:
  case UrlType::Crosshair:
  {
    if (auto const center = m_framework.GetParsedCenterLatLon(); center.IsValid())
    {
      m_framework.StopLocationFollow();
      m_framework.SetViewportCenter(mercator::FromLatLon(center), kLinkZoom);
    }
    if (type == UrlType::Crosshair)
    {
      emit crosshairRequested(QString::fromStdString(m_framework.GetParsedAppName()),
                              QString::fromStdString(m_framework.GetParsedBackUrl()));
      break;
    }
    auto const request = m_framework.GetParsedSearchRequest();
    // Search runs "?" debug commands, e.g. changing the map server: not for links, which any app can send.
    // Trimmed too, in case a command is ever matched after trimming.
    if (QString::fromStdString(request.m_query).trimmed().startsWith(QLatin1Char('?')))
    {
      LOG(LWARNING, ("Ignored a debug command in a link"));
      break;
    }
    if (!request.m_query.empty())
      emit searchRequested(QString::fromStdString(request.m_query), QString::fromStdString(request.m_locale),
                           request.m_isSearchOnMap);
    break;
  }
  case UrlType::OAuth2: break; // Only the dedicated PKCE callback above is accepted.
  default: LOG(LWARNING, ("Unsupported link")); break;
  }
}
}  // namespace sailfish
