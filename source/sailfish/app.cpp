// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include "sailfish/install_paths.hpp"
#include "sailfish/account_settings.hpp"
#include "sailfish/app_info.hpp"
#include "sailfish/app_settings.hpp"
#include "sailfish/bookmark_editor.hpp"
#include "sailfish/bookmarks_io.hpp"
#include "sailfish/bookmarks_model.hpp"
#include "sailfish/countries_model.hpp"
#include "sailfish/desktop_activation.hpp"
#include "sailfish/framework_access.hpp"
#include "sailfish/location_worker.hpp"
#include "sailfish/map_item.hpp"
#include "sailfish/maps_storage.hpp"
#include "sailfish/opening_hours_editor.hpp"
#include "sailfish/osm_account.hpp"
#include "sailfish/review_controller.hpp"
#include "geometry/mercator.hpp"
#include "indexer/feature.hpp"
#include "indexer/feature_algo.hpp"
#include "indexer/feature_utils.hpp"
#include "indexer/scales.hpp"
#include "map/place_page_info.hpp"
#include "sailfish/place_editor.hpp"
#include "sailfish/place_page.hpp"
#include "sailfish/routing.hpp"
#include "sailfish/search_model.hpp"
#include "sailfish/transit_planner.hpp"
#include "sailfish/regional_transit.hpp"
#include "sailfish/url_handler.hpp"
#include "sailfish/world_download.hpp"

#include "map/framework.hpp"

#include "platform/platform.hpp"
#include "platform/preferred_languages.hpp"
#include "platform/settings.hpp"
#include "platform/atlasfish_language.hpp"

#include "base/logging.hpp"

#include <qqml.h>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QEventLoop>
#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlError>
#include <QQuickItem>
#include <QQuickView>
#include <QStandardPaths>
#include <QSurfaceFormat>
#include <QTimer>

#include <atomic>
#include <algorithm>
#include <sys/stat.h>
#include <clocale>
#include <cstdlib>
#include <memory>
#include <thread>

#include <sailfishapp.h>

namespace
{
Framework * g_framework = nullptr;

void SetEnvIfUnset(char const * name, QString const & value)
{
  if (qEnvironmentVariableIsEmpty(name))
    qputenv(name, value.toUtf8());
}

void SetDefaultSurfaceFormat()
{
  // Drape's contexts share resources with the scene graph through the global share context.
  QGuiApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
  QSurfaceFormat format;
  format.setRenderableType(QSurfaceFormat::OpenGLES);
  format.setVersion(3, 0);
  format.setDepthBufferSize(24);
  format.setStencilBufferSize(8);
  QSurfaceFormat::setDefaultFormat(format);
}

// The copy can take minutes, e.g. to a slow memory card, so its progress is shown meanwhile. Without text: the
// strings come from the platform, which may only start once the maps folder is known.
QString MoveDownloads()
{
  if (!sailfish::MapsStorage::HasPendingMove())
    return sailfish::MapsStorage::ApplyPendingMove([](double) {});

  std::unique_ptr<QQuickView> view(SailfishApp::createView());
  view->setSource(QUrl::fromLocalFile(QStringLiteral(ATLASFISH_DATA_DIR "/qml/MovingMaps.qml")));
  view->show();
  std::atomic<double> progress{0};
  QString dir;
  QEventLoop loop;
  std::thread worker([&]
  {
    dir = sailfish::MapsStorage::ApplyPendingMove([&](double copied) { progress = copied; });
    QMetaObject::invokeMethod(&loop, "quit", Qt::QueuedConnection);
  });
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, [&] { view->rootObject()->setProperty("progress", progress.load()); });
  timer.start(500);
  loop.exec();
  worker.join();
  return dir;
}

void SetupPlatform()
{
  // Platform reads these on first use; the defaults match the installed RPM layout and Sailjail.
  SetEnvIfUnset("MWM_RESOURCES_DIR", QStringLiteral(ATLASFISH_DATA_DIR "/data"));
  QString writableDir = MoveDownloads();
  if (writableDir.isEmpty())
    writableDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  QDir().mkpath(writableDir);
  SetEnvIfUnset("MWM_WRITABLE_DIR", writableDir);

  // CoMaps takes the system languages from these variables only, and expects at least one. A system without a
  // language set, like a new emulator, has none: English then.
  bool hasLanguage = false;
  for (char const * name : {"LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG"})
    hasLanguage |= !qEnvironmentVariableIsEmpty(name);
  if (!hasLanguage)
    qputenv("LANG", "en_GB.UTF-8");

  sailfish::AppSettings::InitLogging();
  LOG(LINFO, ("Platform initialised"));
}

void RegisterQmlTypes()
{
  qmlRegisterType<sailfish::MapItem>("app.atlasfish", 1, 0, "MapItem");
  qmlRegisterType<sailfish::CountriesModel>("app.atlasfish", 1, 0, "CountriesModel");
  qmlRegisterType<sailfish::SearchModel>("app.atlasfish", 1, 0, "SearchModel");
  qmlRegisterType<sailfish::TransitPlanner>("app.atlasfish", 1, 0, "TransitPlanner");
  qmlRegisterType<sailfish::RegionalTransit>("app.atlasfish", 1, 0, "RegionalTransit");
  qmlRegisterType<sailfish::BookmarkCategoriesModel>("app.atlasfish", 1, 0, "BookmarkCategoriesModel");
  qmlRegisterType<sailfish::BookmarksModel>("app.atlasfish", 1, 0, "BookmarksModel");
  qmlRegisterType<sailfish::BookmarkEditor>("app.atlasfish", 1, 0, "BookmarkEditor");
  qmlRegisterType<sailfish::PlaceEditor>("app.atlasfish", 1, 0, "PlaceEditor");
  qmlRegisterType<sailfish::PlaceCategories>("app.atlasfish", 1, 0, "PlaceCategories");
  qmlRegisterType<sailfish::OpeningHoursEditor>("app.atlasfish", 1, 0, "OpeningHoursEditor");
  qmlRegisterUncreatableType<sailfish::PlacePage>("app.atlasfish", 1, 0, "PlacePage", "Owned by MapItem");
  qmlRegisterUncreatableType<sailfish::Routing>("app.atlasfish", 1, 0, "Routing", "Owned by MapItem");
  qmlRegisterUncreatableType<sailfish::AppSettings>("app.atlasfish", 1, 0, "AppSettings", "Use appSettings");
  qmlRegisterUncreatableType<sailfish::BookmarksIO>("app.atlasfish", 1, 0, "BookmarksIO", "Use bookmarksIO");
  qmlRegisterUncreatableType<sailfish::WorldDownload>("app.atlasfish", 1, 0, "WorldDownload", "Use worldDownload");
}
}  // namespace

namespace sailfish
{
Framework & GetFramework()
{
  return *g_framework;
}
}  // namespace sailfish

__attribute__((visibility("default"))) int AtlasFishMain(int argc, char * argv[])
{
  ::umask(S_IRWXG | S_IRWXO);
  if (sailfish::ForwardAccountCallback(argc, argv))
    return 0;
  SetDefaultSurfaceFormat();

  std::unique_ptr<QGuiApplication> app(SailfishApp::application(argc, argv));
  // After the application, which sets the system locale: strtod() in platform/measurement_utils.cpp and
  // search/latlon_match.cpp needs dots as decimal separators.
  std::setlocale(LC_NUMERIC, "C");
  app->setOrganizationName(QStringLiteral("app.atlasfish"));
  app->setApplicationName(QStringLiteral("atlasfish"));
  app->setApplicationDisplayName(QStringLiteral("Newuser Atlas"));
  app->setApplicationVersion(QStringLiteral("1.0.10"));

  QStringList const urls = app->arguments().mid(1);
  // Single instance: a second one would write the same settings, bookmarks and edits.
  sailfish::DBusInbox dbusInbox;
  if (!dbusInbox.Claim())
  {
    sailfish::DBusInbox::OpenInRunningApp(urls);
    return 0;
  }

  SetupPlatform();
  sailfish::MigrateAccountSettings();

  std::string selectedLanguage;
  settings::Get("AtlasFishInterfaceLanguage", selectedLanguage);
  auto const canonicalLanguage = cmf_locale::CanonicalChoice(selectedLanguage);
  if (canonicalLanguage != selectedLanguage && cmf_locale::Supported(canonicalLanguage))
  {
    settings::Set("AtlasFishInterfaceLanguage", canonicalLanguage);
    selectedLanguage = canonicalLanguage;
  }
  auto const uiLanguage = cmf_locale::Resolve(selectedLanguage, languages::GetCurrentOrig(), languages::GetCurrentTwine());
  QLocale uiLocale(QString::fromStdString(cmf_locale::QtName(uiLanguage)));
  // Older Qt builds may not recognise a newer locale; keep a safe British fallback.
  if (uiLocale.language() == QLocale::C) uiLocale = QLocale(QStringLiteral("en_GB"));
  QLocale::setDefault(uiLocale);
  QGuiApplication::setLayoutDirection(uiLocale.textDirection());
  std::setlocale(LC_NUMERIC, "C");

  // Acquire on the worker threads while the framework, maps and QML load.
  // This is after single-instance arbitration, storage moves and logging setup.
  sailfish::SailfishLocationService::PrimeForMap();
  Framework framework;
  framework.SetupMeasurementSystem();
  // Only choose a country-name catalogue that was actually installed by the pinned SDK build.
  std::string countryLocale = "en";
  for (auto const & code : cmf_locale::CatalogueOrder(uiLanguage))
    if (QFileInfo::exists(QString::fromStdString(GetPlatform().ResourcesDir() + "countries-strings/" + code + ".json")))
    { countryLocale = code; break; }
  framework.GetStorage().SetLocale(countryLocale);
  g_framework = &framework;
  sailfish::BookmarksNotifier::LoadBookmarks(framework);

  RegisterQmlTypes();

  // Declared before the view, which uses them until it is destroyed.
  sailfish::AppInfo appInfo;
  sailfish::AppSettings appSettings(framework);
  sailfish::OsmAccount osmAccount;
  sailfish::ReviewController reviews(sailfish::review::createServices(),
      QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/reviews-v1");
  reviews.setParent(app.get());
  osmAccount.setReviewController(&reviews);
  reviews.setPlaceOpener([&framework](sailfish::review::Place const & place) {
    auto const origin = mercator::FromLatLon(place.lat, place.lon);
    auto const name = sailfish::review::textKey(place.name);
    double nearest = std::clamp(double(place.radius), 12.0, 50.0);
    auto const rect = mercator::RectByCenterXYAndSizeInMeters(origin, nearest);
    place_page::BuildInfo info;
    info.m_source = place_page::BuildInfo::Source::Search;
    info.m_match = place_page::BuildInfo::Match::Nothing;
    framework.GetDataSource().ForEachInRect([&](FeatureType & ft) {
      if (!ft.HasName() || ft.GetGeomType() == feature::GeomType::Line) return;
      auto const center = feature::GetCenter(ft);
      double const distance = mercator::DistanceOnEarth(origin, center);
      if (distance > nearest) return;
      ft.ForEachName([&](auto, std::string_view candidate) {
        auto const label = QString::fromUtf8(candidate.data(), static_cast<int>(candidate.size()));
        if (sailfish::review::textKey(label) != name) return base::ControlFlow::Continue;
        nearest = distance;
        info.m_featureId = ft.GetID();
        info.m_mercator = center;
        return base::ControlFlow::Break;
      });
    }, rect, scales::GetUpperScale());
    if (!info.m_featureId.IsValid()) return false;
    framework.StopLocationFollow();
    framework.SetViewportCenter(info.m_mercator, 17);
    framework.BuildAndSetPlacePageInfo(info);
    return true;
  });
  sailfish::BookmarksIO bookmarksIO(framework);
  sailfish::MapsStorage mapsStorage(framework);
  sailfish::DownloadStatus downloads(framework.GetStorage());
  sailfish::WorldDownload worldDownload(framework);
  sailfish::UrlHandler urlHandler(framework, bookmarksIO);
  // The OpenStreetMap login in the browser returns by the dedicated atlasfish://oauth2/osm/callback link.
  QObject::connect(&urlHandler, &sailfish::UrlHandler::oauth2CodeReceived, &osmAccount,
                   &sailfish::OsmAccount::LoginWithCode);
  dbusInbox.SetHandler(urlHandler);
  std::unique_ptr<QQuickView> view(SailfishApp::createView());
  view->rootContext()->setContextProperty(QStringLiteral("appInfo"), &appInfo);
  view->rootContext()->setContextProperty(QStringLiteral("appSettings"), &appSettings);
  view->rootContext()->setContextProperty(QStringLiteral("mangrove"), &reviews);
  view->rootContext()->setContextProperty(QStringLiteral("osmAccount"), &osmAccount);
  view->rootContext()->setContextProperty(QStringLiteral("bookmarksIO"), &bookmarksIO);
  view->rootContext()->setContextProperty(QStringLiteral("urlHandler"), &urlHandler);
  view->rootContext()->setContextProperty(QStringLiteral("mapsStorage"), &mapsStorage);
  view->rootContext()->setContextProperty(QStringLiteral("downloads"), &downloads);
  view->rootContext()->setContextProperty(QStringLiteral("worldDownload"), &worldDownload);
  // A local file loads synchronously.
  view->setSource(QUrl::fromLocalFile(QStringLiteral(ATLASFISH_DATA_DIR "/qml/" SAILFISH_APP_NAME ".qml")));
  if (view->status() != QQuickView::Ready)
  {
    for (auto const & error : view->errors())
      LOG(LERROR, (error.toString().toStdString()));
    return EXIT_FAILURE;
  }
  view->show();
  if (!urls.isEmpty())
    urlHandler.openUrl(urls);

  return app->exec();
}
