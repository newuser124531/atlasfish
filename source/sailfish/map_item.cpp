// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include "sailfish/map_item.hpp"

#include "sailfish/app_settings.hpp"
#include "sailfish/bookmarks_model.hpp"
#include "sailfish/countries_model.hpp"
#include "sailfish/elevation.hpp"
#include "sailfish/framework_access.hpp"
#include "sailfish/helpers.hpp"
#include "sailfish/location_policy.hpp"
#include "sailfish/indoor_positioning.hpp"
#include "sailfish/position_monitor.hpp"
#include "sailfish/transit_planner.hpp"
#include "sailfish/location_worker.hpp"
#include "sailfish/place_page.hpp"
#include "sailfish/routing.hpp"

#include "map/framework.hpp"
#include "map/gps_tracker.hpp"

#include "drape_frontend/drape_engine.hpp"
#include "drape_frontend/user_event_stream.hpp"
#include "drape_frontend/visual_params.hpp"

#include "indexer/map_style.hpp"

#include "storage/country_info_getter.hpp"
#include "storage/storage.hpp"
#include "storage/storage_helpers.hpp"

#include "platform/platform.hpp"
#include "platform/distance.hpp"
#include "platform/settings.hpp"

#include "geometry/angles.hpp"
#include "geometry/mercator.hpp"

#include "base/assert.hpp"
#include "base/logging.hpp"
#include "base/math.hpp"

#include <QAccelerometer>
#include <QCompass>
#include <QDateTime>
#include <QGuiApplication>
#include <QOpenGLContext>
#include <QPointer>
#include <QQuickWindow>
#include <QSGSimpleTextureNode>
#include <QScreen>
#include <QTouchEvent>

#include <algorithm>
#include <cmath>
#include <optional>
#include <limits>
#include <utility>

namespace sailfish
{
namespace
{
// Bit mask of the layers tapped in the layers sheet.
// Below it, in m/s, the speed of a standing phone is GPS noise.
double constexpr kMinShownSpeed = 0.5;
// QCompassReading::calibrationLevel() thresholds of the two calibration notices.
double constexpr kCalibrationRecommended = 0.67;
double constexpr kCalibrationRequired = 0.34;
int constexpr kLocationInitialRetryMs = 8000;
int constexpr kLocationMaxRetryMs = 60000;
int constexpr kLocationErrorRetryMs = 5000;
int constexpr kGuidanceReconnectMs = 12000;
int constexpr kGuidanceIntervalMs = 1000;
int constexpr kMapIntervalMs = 3000;
int constexpr kSatelliteColdStartMs = 135000;
int constexpr kBackgroundLocationGraceMs = 60000;

static_assert(MapItem::Walking == static_cast<int>(MapMode::Walking));
static_assert(MapItem::Cycling == static_cast<int>(MapMode::Cycling));
static_assert(MapItem::Driving == static_cast<int>(MapMode::Driving));
static_assert(MapItem::PublicTransport == static_cast<int>(MapMode::PublicTransport));
static_assert(MapItem::PendingPosition == static_cast<int>(location::PendingPosition));
static_assert(MapItem::NotFollowNoPosition == static_cast<int>(location::NotFollowNoPosition));
static_assert(MapItem::NotFollow == static_cast<int>(location::NotFollow));
static_assert(MapItem::Follow == static_cast<int>(location::Follow));
static_assert(MapItem::FollowAndRotate == static_cast<int>(location::FollowAndRotate));

// Drape presents into a framebuffer and reports the used part as a normalized rect. The framebuffers rotate, so the
// texture wrapper is recreated for each new frame; that only wraps the id, without a copy.
class MapTextureNode : public QSGSimpleTextureNode
{
public:
  MapTextureNode()
  {
    setTextureCoordinatesTransform(QSGSimpleTextureNode::MirrorVertically);
    // setTexture() then deletes the previous wrapper.
    setOwnsTexture(true);
  }

  void Update(QQuickWindow * window, GLuint id, QSize const & textureSize, QSize const & usedSize)
  {
    if (!texture() || id != m_id || textureSize != m_textureSize)
    {
      setTexture(window->createTextureFromId(id, textureSize));
      m_id = id;
      m_textureSize = textureSize;
    }
    setSourceRect(0, 0, usedSize.width(), usedSize.height());
  }

private:
  GLuint m_id = 0;
  QSize m_textureSize;
};
}  // namespace

MapItem::MapItem(QQuickItem * parent)
  : QQuickItem(parent)
  , m_framework(GetFramework())
  , m_locationService(SailfishLocationService::TakeForMap())
  , m_indoor(std::make_unique<IndoorPositioning>())
  , m_monitor(std::make_unique<PositionMonitor>())
  , m_placePage(std::make_unique<PlacePage>(m_framework))
  , m_routing(std::make_unique<Routing>(m_framework, [this] { return routePlanningPosition(); },
                                        [this] { return GuidancePositionReady(); }))
  , m_compass(new QCompass(this))
{
  m_compass->setSkipDuplicates(true);
  connect(m_compass, &QCompass::readingChanged, this, &MapItem::OnCompassReading);

  setFlag(ItemHasContents);
  setAcceptedMouseButtons(Qt::LeftButton);

  connect(this, &QQuickItem::windowChanged, this, &MapItem::OnWindowChanged);
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, &MapItem::OnApplicationStateChanged);
  connect(m_routing.get(), &Routing::navigatingChanged, this, [this] { UpdateLocationService(); });
  connect(m_routing.get(), &Routing::drivingRecoveryChanged, this, [this] { UpdateLocationService(); });
  connect(m_routing.get(), &Routing::pointsChanged, this, [this] { UpdateLocationService(); });
  connect(m_routing.get(), &Routing::waitingToStartChanged, this, [this] { UpdateLocationService(); });
  m_locationRetry.setSingleShot(true);
  m_locationExpiry.setSingleShot(true);
  m_locationExpiry.setTimerType(Qt::PreciseTimer);
  m_locationGrace.setSingleShot(true);
  m_approximateExpiry.setSingleShot(true);
  m_approximateExpiry.setTimerType(Qt::PreciseTimer);
  connect(m_locationService.get(), &SailfishLocationService::positionUpdated, this, &MapItem::OnMeasuredPosition);
  connect(m_indoor.get(), &IndoorPositioning::positionUpdated, this, &MapItem::OnMeasuredPosition);
  m_motionPolicy.setInterval(5000);
  connect(&m_motionPolicy, &QTimer::timeout, this, &MapItem::UpdateIndoorSources);
  connect(m_locationService.get(), &SailfishLocationService::errorOccurred, this, &MapItem::OnLocationError);
  connect(&m_locationRetry, &QTimer::timeout, this, &MapItem::ReconnectLocation);
  connect(&m_locationExpiry, &QTimer::timeout, this, &MapItem::InvalidateLocation);
  connect(&m_locationGrace, &QTimer::timeout, this, &MapItem::UpdateLocationService);
  connect(&m_approximateExpiry, &QTimer::timeout, this, &MapItem::RefreshApproximateLocation);
  m_planningRequest.setSingleShot(true);
  connect(&m_planningRequest, &QTimer::timeout, this, &MapItem::UpdateLocationService);

  m_countryProgress.setSingleShot(true);
  m_countryProgress.setInterval(180);
  connect(&m_countryProgress, &QTimer::timeout, this, &MapItem::UpdateCurrentCountry);
  m_storageSlot = m_framework.GetStorage().Subscribe([this](storage::CountryId const &) {
    m_countryProgress.stop();
    UpdateCurrentCountry();
  }, [this](storage::CountryId const &, downloader::Progress const &) {
    if (!m_countryProgress.isActive())
      m_countryProgress.start();
  });

  m_simulationTimer.setInterval(1000);
  connect(&m_simulationTimer, &QTimer::timeout, this, &MapItem::SimulateLocation);
}

MapItem::~MapItem()
{
  // The listeners capture this.
  m_framework.SetTrackRecordingUpdateHandler(nullptr);
  m_framework.GetIsolinesManager().SetStateListener({});
  m_framework.SetCurrentCountryChangedListener({});
  m_framework.SetMyPositionModeListener(nullptr);
  m_framework.SetUserPositionListener(nullptr);
  m_framework.GetStorage().Unsubscribe(m_storageSlot);
  m_locationRetry.stop();
  m_locationExpiry.stop();
  m_planningRequest.stop();
  m_locationActive = false;
  m_motionPolicy.stop();
  if (m_motion)
    m_motion->stop();
  m_indoor->SetActive(false);
  m_monitor->End();
  m_locationService.reset();
  if (!m_contextFactory)
    return;

  m_framework.EnterBackground();
  m_framework.SetRenderingDisabled(true);
  m_contextFactory->PrepareToShutdown();
  m_framework.DestroyDrapeEngine();
  m_contextFactory.reset();
}

void MapItem::setTransitGuiding(bool enabled)
{
  if (m_transitGuiding == enabled)
    return;
  m_transitGuiding = enabled;
  UpdateLocationService();
  emit transitGuidingChanged();
}

void MapItem::setTransitRoutes(QVariantList const & routes)
{
  m_transitRoutes = routes;
  m_transitProjectionDirty = true;
  m_transitProjection.clear();
}

namespace
{
std::optional<m2::PointD> ValidTransitPoint(QVariant const & value)
{
  auto const ll = value.toMap();
  bool okLat = false, okLon = false;
  auto const lat = ll.value("lat").toDouble(&okLat), lon = ll.value("lon").toDouble(&okLon);
  if (!okLat || !okLon || !std::isfinite(lat) || !std::isfinite(lon) || std::abs(lat) > 85 || std::abs(lon) > 180)
    return {};
  return mercator::FromLatLon(lat, lon);
}
}

bool MapItem::fitTransitRoutes(QVariantList const & endpoints, int selected)
{
  if (selected < 0 || selected >= m_transitRoutes.size() || endpoints.size() != 2) return false;
  auto const start = ValidTransitPoint(endpoints.front()), finish = ValidTransitPoint(endpoints.back());
  if (!start || !finish || std::abs(start->x - finish->x) > 180.0) return false;
  double minX = std::min(start->x, finish->x), maxX = std::max(start->x, finish->x);
  double minY = std::min(start->y, finish->y), maxY = std::max(start->y, finish->y);
  // Reject grossly out-of-range provider geometry instead of zooming to a different continent.
  double const extra = std::max(0.03, 3.0 * std::max(maxX - minX, maxY - minY));
  double const loX = minX - extra, hiX = maxX + extra, loY = minY - extra, hiY = maxY + extra;
  for (auto const & leg : m_transitRoutes.at(selected).toMap().value("legs").toList())
    for (auto const & coord : leg.toMap().value("geometry").toList())
      if (auto const p = ValidTransitPoint(coord); p && p->x >= loX && p->x <= hiX && p->y >= loY && p->y <= hiY)
      {
        minX = std::min(minX, p->x); maxX = std::max(maxX, p->x);
        minY = std::min(minY, p->y); maxY = std::max(maxY, p->y);
      }
  if (maxX - minX > 180.0) return false;
  double const padx = std::max(0.0005, (maxX - minX) * 0.15);
  double const pady = std::max(0.0005, (maxY - minY) * 0.15);
  // The previous 3-argument call passed true as maxScale=1. Use the explicit 4-argument overload.
  UpdateVisibleViewport();
  m_framework.ShowRect(m2::RectD(minX - padx, minY - pady, maxX + padx, maxY + pady), -1, true, true);
  return true;
}

bool MapItem::fitNativeRoute()
{
  auto const & points=m_framework.GetRoutingManager().GetRoutePolyline().GetPolyline().GetPoints();
  if (points.size()<2) return false;
  double minX=points.front().x,maxX=minX,minY=points.front().y,maxY=minY;
  for(auto const & p:points)
  {
    if (!std::isfinite(p.x)||!std::isfinite(p.y)) return false;
    minX=std::min(minX,p.x);maxX=std::max(maxX,p.x);minY=std::min(minY,p.y);maxY=std::max(maxY,p.y);
  }
  if (maxX-minX>180) return false;
  double const padx=std::max(0.0005,(maxX-minX)*0.15), pady=std::max(0.0005,(maxY-minY)*0.15);
  UpdateVisibleViewport();
  m_framework.ShowRect(m2::RectD(minX-padx,minY-pady,maxX+padx,maxY+pady),-1,true,true);
  return true;
}

void MapItem::fitSelectedPlace()
{
  if (!m_framework.HasPlacePageInfo()) return;
  auto const p = m_framework.GetCurrentPlacePageInfo().GetMercator();
  UpdateVisibleViewport();
  double constexpr delta = 0.0015;
  m_framework.ShowRect(m2::RectD(p.x-delta,p.y-delta,p.x+delta,p.y+delta), -1, true, true);
}

void MapItem::markSearchSelection()
{
  if (!m_framework.HasPlacePageInfo())
    return;
  m_searchSelection = m_framework.GetCurrentPlacePageInfo().GetMercator();
  UpdateSearchSelectionPixel();
}

bool MapItem::isSearchSelection() const
{
  return m_searchSelection && m_framework.HasPlacePageInfo() &&
         *m_searchSelection == m_framework.GetCurrentPlacePageInfo().GetMercator();
}

void MapItem::clearSearchSelection()
{
  m_searchSelection.reset();
  UpdateSearchSelectionPixel();
}

void MapItem::UpdateSearchSelectionPixel()
{
  auto const pixel = isSearchSelection() ? ProjectMapPoint(*m_searchSelection) : QPointF{-1, -1};
  if (m_searchSelectionPixel != pixel)
  {
    m_searchSelectionPixel = pixel;
    emit searchSelectionPixelChanged();
  }
}

QPointF MapItem::ProjectMapPoint(m2::PointD const & mercator) const
{
  auto engine = m_framework.GetDrapeEngine();
  if (auto screen = engine ? engine->SailNavScreen() : nullptr)
  {
    auto const point = screen->GtoP(mercator);
    if (!screen->IsReverseProjection3d(point))
    {
      auto const projected = screen->PtoP3d(point);
      if (std::isfinite(projected.x) && std::isfinite(projected.y))
        return {projected.x, projected.y};
    }
  }
  return {-1, -1};
}

void MapItem::OnMapFramePresented()
{
  update();
  if (m_searchSelection)
    UpdateSearchSelectionPixel();
  if (ApproximateLocation())
    UpdateApproximatePositionPixel();
}

QVariantMap MapItem::projectTransitRoutes()
{
  auto engine = m_framework.GetDrapeEngine();
  if (!engine)
    return {};
  auto const screen = engine->SailNavScreen();
  if (!screen)
    return {};
  if (!m_transitProjectionDirty && m_transitScreen == screen)
    return {};
  m_transitScreen = screen;
  m_transitProjectionDirty = false;
  QVariantList segments;
  for (int i = 0; i < m_transitRoutes.size(); ++i)
    for (auto const & legValue : m_transitRoutes.at(i).toMap().value("legs").toList())
    {
      auto const leg = legValue.toMap();
      auto const coords = leg.value("geometry").toList();
      if (coords.size() < 2 || std::any_of(coords.begin(), coords.end(), [](QVariant const & coord) { return !ValidTransitPoint(coord); }))
        continue;
      QVariantList pixels;
      // Limit per-frame allocations while retaining the endpoints of every leg.
      int const stride = std::max(1, (coords.size() + 599) / 600);
      auto append = [&](QVariant const & coord)
      {
        auto const point = ValidTransitPoint(coord);
        if (!point) return;
        auto const p = screen->GtoP(*point);
        if (std::isfinite(p.x) && std::isfinite(p.y))
          pixels.append(QVariantMap{{"x", p.x}, {"y", p.y}});
      };
      for (int j = 0; j < coords.size() - 1; j += stride)
        append(coords.at(j));
      append(coords.last());
      if (pixels.size() >= 2)
        segments.append(QVariantMap{{"route", i}, {"walk", leg.value("walk")},
                                   {"color", leg.value("color")}, {"approximate", leg.value("geometryApproximate")}, {"points", pixels}});
    }
  m_transitProjection = segments;
  return QVariantMap{{"segments", segments}};
}

bool MapItem::PickTransitRoute(QPointF const & point)
{
  if (!m_transitPickEnabled || m_transitRoutes.isEmpty())
    return false;
  double best = 22.0 * 22.0;
  int route = -1;
  for (auto const & value : m_transitProjection)
  {
    auto const segment = value.toMap();
    auto const points = segment.value("points").toList();
    for (int j = 1; j < points.size(); ++j)
    {
      auto const a = points.at(j - 1).toMap(), b = points.at(j).toMap();
      double const ax = a.value("x").toDouble(), ay = a.value("y").toDouble();
      double const dx = b.value("x").toDouble() - ax, dy = b.value("y").toDouble() - ay;
      double const norm = dx * dx + dy * dy;
      double const t = norm > 0 ? std::clamp(((point.x() - ax) * dx + (point.y() - ay) * dy) / norm, 0.0, 1.0) : 0.0;
      double const ex = point.x() - ax - t * dx, ey = point.y() - ay - t * dy;
      double const dist = ex * ex + ey * ey;
      if (dist < best)
      {
        best = dist;
        route = segment.value("route").toInt();
      }
    }
  }
  if (route < 0)
    return false;
  emit transitRouteTapped(route);
  return true;
}

QVariantMap MapItem::receiverStatus() const
{
  auto status = m_locationService->receiverStatus();
  auto const online = m_indoor->Status();
  auto const measured = m_monitor->Status();
  for (auto it = online.constBegin(); it != online.constEnd(); ++it)
    status.insert(it.key(), it.value());
  for (auto it = measured.constBegin(); it != measured.constEnd(); ++it)
    status.insert(it.key(), it.value());
  status.insert("active", m_locationActive && !simulatingLocation());
  return status;
}

void MapItem::attachPositioning(QObject * object)
{
  auto * planner = qobject_cast<TransitPlanner *>(object);
  if (!planner)
    return;
  auto const apply = [this, planner] {
    m_indoor->Configure(onlinePositioning(), planner->positioningKey());
  };
  connect(planner, &TransitPlanner::changed, this, apply);
  connect(this, &MapItem::onlinePositioningChanged, planner, apply);
  connect(planner, &QObject::destroyed, this, [this] { m_indoor->Configure(false, {}); });
  apply();
}

bool MapItem::onlinePositioning() const
{
  // Preserve a deliberate Sailfish-only selection from earlier versions.
  // Both previous online choices now use automatic provider selection.
  int selected = 1;
  settings::TryGet("AtlasFishRadioLookup", selected);
  return selected != 0;
}

void MapItem::setOnlinePositioning(bool enabled)
{
  if (enabled == onlinePositioning())
    return;
  settings::Set("AtlasFishRadioLookup", enabled ? 1 : 0);
  emit onlinePositioningChanged();
}

bool MapItem::comparePositions(bool enabled)
{
  return m_monitor->Compare(enabled);
}

void MapItem::UpdateIndoorSources()
{
  // Extra radio lookups operate in the foreground or during active guidance.
  bool const wanted = m_liveLocation && !m_locationUnavailable &&
                      (!m_inBackground || m_routing->navigating() || m_transitGuiding);
  m_indoor->SetActive(wanted);
  if (wanted && !m_motionPolicy.isActive())
    m_motionPolicy.start();
  if (!wanted)
    m_motionPolicy.stop();
  if (!wanted || !IndoorPositioning::Policy().motion)
  {
    if (m_motion && m_motion->isActive())
      m_motion->stop();
    return;
  }
  if (!m_motion)
  {
    m_motion = new QAccelerometer(this);
    m_motion->setDataRate(5);
    connect(m_motion, &QAccelerometer::readingChanged, this, [this] {
      if (auto * r = m_motion->reading())
        m_monitor->Motion(r->x(), r->y(), r->z());
    });
  }
  if (!m_motion->isActive())
    m_motion->start();
}

QVariantMap MapItem::planningPosition() const
{
  if (simulatingLocation()) return {};
  auto const now = QDateTime::currentMSecsSinceEpoch();
  auto usable = [now](QVariantMap const & p) {
    double const stamp = p.value("received").toDouble(), accuracy = p.value("accuracy").toDouble();
    return !p.value("simulated").toBool() && positioning::Fresh(stamp, now, positioning::kMapAgeMs) &&
           positioning::Measured(accuracy, positioning::kPlanningAccuracyM);
  };
  bool const primary = usable(m_transitPosition), secondary = usable(m_planningPosition);
  if (primary && (!secondary || m_transitPosition.value("accuracy").toDouble() <= m_planningPosition.value("accuracy").toDouble())) return m_transitPosition;
  return secondary ? m_planningPosition : QVariantMap();
}

QVariantMap MapItem::routePlanningPosition() const
{
  if (simulatingLocation() || m_locationUnavailable)
    return {};
  if (GuidancePositionReady())
    return m_transitPosition;
  if (m_journeyEstimate)
  {
    auto const & fix = *m_journeyEstimate;
    auto const stamp = fix.m_timestamp * 1000.0;
    if (positioning::CanStartFromEstimate(stamp, fix.m_horizontalAccuracy, QDateTime::currentMSecsSinceEpoch()))
      return {{"lat", fix.m_latitude}, {"lon", fix.m_longitude}, {"accuracy", fix.m_horizontalAccuracy},
              {"received", stamp}, {"planningOnly", true}, {"simulated", false}};
  }
  auto const current = planningPosition();
  if (!current.isEmpty())
    return current;

  // Expiry of live guidance must not also erase the last planning origin.
  if (positioning::Measured(m_planningPosition.value("accuracy").toDouble(), positioning::kPlanningAccuracyM) &&
      positioning::Fresh(m_planningPosition.value("received").toDouble(), QDateTime::currentMSecsSinceEpoch(),
                         positioning::kLastKnownAgeMs))
    return m_planningPosition;
  // A recent neighbourhood estimate is enough to draw a route for review.
  auto const * preview = ApproximateLocation();
  if (!preview || !positioning::Measured(preview->m_horizontalAccuracy, positioning::kPlanningAccuracyM) ||
      !positioning::Fresh(preview->m_timestamp * 1000.0, QDateTime::currentMSecsSinceEpoch(),
                          positioning::kLastKnownAgeMs))
    return {};
  return {{"lat", preview->m_latitude}, {"lon", preview->m_longitude}, {"planningOnly", true},
          {"accuracy", preview->m_horizontalAccuracy}, {"received", preview->m_timestamp * 1000.0}};
}

void MapItem::retryRouteLocation()
{
  if (m_inBackground || simulatingLocation())
    return;
  m_keepMapLocation = true;
  UpdateLocationService();
  if (m_locationUnavailable)
  {
    m_locationRetryDelayMs = kLocationInitialRetryMs;
    ReconnectLocation();
  }
  m_locationService->PreferSatellite();
}

void MapItem::requestSailNavLocation()
{
  if (m_inBackground || simulatingLocation() || m_liveLocation || m_planningRequest.isActive() ||
      positioning::Measured(planningPosition().value("accuracy").toDouble(), positioning::kMapAccuracyM))
    return;
  m_planningRequest.start(20000);
  UpdateLocationService();
}

QVariantMap MapItem::describeSailNavPoint(double lat, double lon) const
{
  if (!std::isfinite(lat) || !std::isfinite(lon) || std::abs(lat) > 85 || std::abs(lon) > 180)
    return {};
  auto const pos = mercator::FromLatLon(lat, lon);
  QString name = QString::fromStdString(m_framework.GetAddressAtPoint(pos).FormatAddress());
  if (name.isEmpty()) name = FormatLatLon(lat, lon);
  return QVariantMap{{"lat", lat}, {"lon", lon}, {"name", name}};
}

QVariantMap MapItem::transitBoardPoint() const
{
  auto const hasPlace = m_framework.HasPlacePageInfo();
  auto const p = hasPlace ? m_framework.GetCurrentPlacePageInfo().GetMercator() : m_framework.GetViewportCenter();
  auto const ll = mercator::ToLatLon(p);
  QString const name = hasPlace ? QString::fromStdString(m_framework.GetCurrentPlacePageInfo().GetTitle()) : QStringLiteral("Near map centre");
  return QVariantMap{{"name", name}, {"lat", ll.m_lat}, {"lon", ll.m_lon}};
}

void MapItem::zoomIn()
{
  m_framework.Scale(Framework::SCALE_MAG, true);
}

void MapItem::zoomOut()
{
  m_framework.Scale(Framework::SCALE_MIN, true);
}

void MapItem::switchMyPositionMode()
{
  if (m_locationLost && !simulatingLocation())
  {
    m_keepMapLocation = true;
    m_locateDeadlineMs = QDateTime::currentMSecsSinceEpoch() + kSatelliteColdStartMs;
    m_previewCentered = false;
    if (!m_contextFactory)
      return;

    LOG(LINFO, ("Locate requested on the map"));
    bool const retryUnavailable = m_locationActive && m_locationUnavailable;
    if (m_myPositionMode == location::NotFollowNoPosition)
      m_framework.StartPendingPositionMode();
    UpdateLocationService();
    if (retryUnavailable)
    {
      m_locationRetryDelayMs = kLocationInitialRetryMs;
      ReconnectLocation();
    }
    CenterOnApproximateLocation();
    m_locationService->PreferSatellite();
    return;
  }
  if (m_contextFactory)
  {
    m_keepMapLocation = false;
    m_framework.SwitchMyPositionNextMode();
  }
}

int MapItem::mapMode() const
{
  return static_cast<int>(m_framework.CurrentMapMode());
}

void MapItem::setMapMode(int mode)
{
  if (mode < Walking || mode > PublicTransport) return;
  m_framework.SwitchToMapMode(static_cast<::MapMode>(mode), true);
  // Only an active car navigation session may override the selected appearance.
  if (m_routing->navigating()) m_routing->UpdateNavigationStyle();
  emit layersChanged();
}

int MapItem::enabledLayers() const
{
  int mask = 0;
  auto const set = [&mask](Layer layer, bool enabled)
  {
    if (enabled)
      mask |= 1 << layer;
  };
  set(Outdoor, m_framework.HasOutdoorLayer());
  set(ContourLines, m_framework.HasContourLinesLayer());
  set(Buildings3d, m_framework.HasBuildings3d());
  set(TransitLines, m_framework.PublicTransportMapModeHasTransitLines());
  return mask;
}

void MapItem::setLayerEnabled(int layer, bool enabled)
{
  switch (layer)
  {
  case Outdoor:
    m_framework.SetOutdoorLayer(enabled);
    m_routing->UpdateNavigationStyle();
    break;
  case ContourLines: m_framework.SetContourLinesLayer(enabled); break;
  case Buildings3d: m_framework.SetBuildings3d(enabled); break;
  case TransitLines: m_framework.PublicTransportMapModeSetTransitLines(enabled); break;
  default: ASSERT(false, ("Unknown layer", layer)); return;
  }
  emit layersChanged();
}

void MapItem::OnMyPositionModeChanged(location::EMyPositionMode mode)
{
  bool const changed = mode != m_myPositionMode;
  m_myPositionMode = mode;
  if (mode == location::PendingPosition)
    m_keepMapLocation = true;
  else if (m_keepMapLocation)
  {
    if (mode == location::NotFollowNoPosition)
      // Retain an outstanding request when the renderer times out without a fix.
      settings::Set("LastLocationStateMode", location::PendingPosition);
    else
      m_keepMapLocation = false;
  }
  UpdateLocationService();
  if (changed)
    emit myPositionModeChanged();
}

bool MapItem::GuidancePositionReady() const
{
  return simulatingLocation() || (!m_locationLost &&
      positioning::Fresh(m_lastLocationStamp, QDateTime::currentMSecsSinceEpoch(), positioning::kGuidanceAgeMs) &&
      positioning::Measured(m_transitPosition.value("accuracy").toDouble(), positioning::kMapAccuracyM));
}

void MapItem::UpdateLocationService()
{
  if (!m_contextFactory)
    return;

  bool const precise = !simulatingLocation() &&
      (m_framework.IsTrackRecordingEnabled() || m_routing->navigating() || m_routing->waitingToStart() || m_transitGuiding ||
       (!m_inBackground && (m_routing->drivingRecoveryPending() || m_routing->active())));
  bool const wasPrecise = std::exchange(m_preciseLocation, precise);
  bool const mapLocationWanted = m_keepMapLocation || m_myPositionMode != location::NotFollowNoPosition;
  m_liveLocation = !simulatingLocation() &&
      (precise || (mapLocationWanted && (!m_inBackground || m_locationGrace.isActive())));
  if (m_liveLocation)
    m_planningRequest.stop();
  bool const active = m_liveLocation || m_planningRequest.isActive();
  bool const wasActive = std::exchange(m_locationActive, active);
  if (active && !wasActive)
  {
    m_locationRetryDelayMs = kLocationInitialRetryMs;
    ReconnectLocation();
    m_monitor->Begin(m_locationService->startedMs());
    if (precise)
      m_locationService->PreferSatellite();
  }
  else if (active && wasPrecise != precise)
  {
    m_locationService->SetInterval(precise || m_locationLost ? kGuidanceIntervalMs : kMapIntervalMs);
    if (precise)
      m_locationService->PreferSatellite();
  }
  else if (!active && wasActive)
  {
    m_locationRetry.stop();
    m_locateDeadlineMs = 0;
    ClearApproximateLocation();
    m_locationService->Stop();
    m_monitor->End();
    SetLocationUnavailable(false);
  }

  if (precise && !wasPrecise && !m_locationLost)
  {
    if (!GuidancePositionReady())
      InvalidateLocation();
    else
    {
      auto const age = std::max(0.0, QDateTime::currentMSecsSinceEpoch() - m_lastLocationStamp);
      m_locationExpiry.start(static_cast<int>(std::ceil(positioning::kGuidanceAgeMs - age)));
    }
  }

  UpdateIndoorSources();
  if (m_liveLocation && !m_inBackground)
    m_compass->start();
  else
    m_compass->stop();
}

void MapItem::ReconnectLocation()
{
  if (!m_locationActive)
    return;

  if (m_locationService->IsActive())
    LOG(LINFO, ("Refreshing location provider"));
  SetLocationUnavailable(false);
  m_locationRetry.start(m_locationRetryDelayMs);
  m_locationRetryDelayMs = std::min(m_locationRetryDelayMs * 2, kLocationMaxRetryMs);
  m_locationService->Restart(kGuidanceIntervalMs);
}

void MapItem::InvalidateLocation()
{
  m_locationExpiry.stop();
  if (std::exchange(m_locationLost, true))
    return;
  if (m_locationActive && m_locationRetry.remainingTime() > kGuidanceReconnectMs)
    m_locationRetry.start(kGuidanceReconnectMs);

  m_keepMapLocation = m_keepMapLocation || m_myPositionMode != location::NotFollowNoPosition;
  if (!m_locationUnavailable && !m_transitPosition.value("simulated").toBool() &&
      m_transitPosition.value("received").toDouble() > m_planningPosition.value("received").toDouble())
  {
    m_planningPosition = m_transitPosition;
    m_planningPosition["planningOnly"] = true;
  }
  m_transitPosition.clear();
  if (m_journeyEstimate)
    ShowApproximateLocation(*m_journeyEstimate, QDateTime::currentMSecsSinceEpoch());
  if (m_routing->navigating())
    m_routing->SuspendGuidance();
  m_framework.OnLocationError(location::ETimeout);
  if (!m_positionInfo.isEmpty())
  {
    m_positionInfo.clear();
    emit positionInfoChanged();
  }
  emit transitPositionChanged();
  emit locationLostChanged();
}

void MapItem::SetLocationUnavailable(bool unavailable)
{
  if (std::exchange(m_locationUnavailable, unavailable) != unavailable)
  {
    UpdateIndoorSources();
    if (unavailable)
      m_monitor->Compare(false);
    emit locationUnavailableChanged();
  }
}

void MapItem::OnLocationError(location::TLocationError errorCode)
{
  if (!m_locationActive || simulatingLocation() || errorCode == location::ENoError)
    return;

  bool const locationDisabled = errorCode == location::EDenied || errorCode == location::EGPSIsOff;
  if (errorCode != location::ETimeout && m_locationRetryDelayMs <= 2 * kLocationInitialRetryMs &&
      m_locationRetry.remainingTime() > kLocationErrorRetryMs)
  {
    // Retry early on the first provider error. Later attempts keep their backoff.
    m_locationRetry.start(kLocationErrorRetryMs);
    m_locationRetryDelayMs = 2 * kLocationInitialRetryMs;
  }

  LOG(LWARNING, ("Location error:", errorCode));
  if (locationDisabled)
  {
    SetLocationUnavailable(true);
    m_journeyEstimate.reset();
    ClearApproximateLocation();
    if (!m_planningPosition.isEmpty())
    {
      m_planningPosition.clear();
      if (m_locationLost)
        emit transitPositionChanged();
    }
    InvalidateLocation();
  }
  if (errorCode == location::EDenied && !std::exchange(m_locationErrorShown, true))
    emit notice(Localized("location_is_disabled_long_text"));
}

void MapItem::OnLocationUpdated(location::GpsInfo const & info)
{
  OnMeasuredPosition(info, QStringLiteral("GeoClue"));
}

void MapItem::OnMeasuredPosition(location::GpsInfo const & info, QString const & source)
{
  if (!m_locationActive || simulatingLocation() || !info.IsValid())
    return;

  double const now = QDateTime::currentMSecsSinceEpoch();
  double const stamp = info.m_timestamp * 1000.0;
  double const age = now - stamp;
  double const accuracy = info.m_horizontalAccuracy;
  if (!std::isfinite(stamp) || stamp <= 0 || stamp > now ||
      !std::isfinite(info.m_latitude) || !std::isfinite(info.m_longitude) ||
      std::abs(info.m_latitude) > 90 || std::abs(info.m_longitude) > 180)
    return;

  if (source == "GNSS" && positioning::NewReceiverFix(stamp, accuracy, m_locationService->startedMs(), now) &&
      accuracy <= 40 && age < 5000)
    m_indoor->PreciseSatellite();
  if (!m_locationLost && m_monitor->KeepCurrent(info.m_latitude, info.m_longitude, stamp, accuracy, info.m_speed, now))
    return;

  // Keep the latest useful origin when a less precise source wins the next
  // callback. A cached estimate must never advance the live-fix clock.
  if (!m_locationUnavailable && positioning::CanStartFromEstimate(stamp, accuracy, now))
  {
    auto const previous = m_journeyEstimate ? m_journeyEstimate->m_timestamp * 1000.0 : 0.0;
    if (!m_journeyEstimate || positioning::Newer(stamp, previous, now) ||
        (stamp == previous && accuracy < m_journeyEstimate->m_horizontalAccuracy))
      m_journeyEstimate = info;
  }

  // A fresh network observation means the combined provider is responsive.
  // Leave it running while the independent GNSS request acquires a fix.
  if (positioning::Fresh(stamp, now, positioning::kMapAgeMs) &&
      positioning::Measured(accuracy, positioning::kCoarsePreviewAccuracyM) &&
      positioning::Newer(stamp, m_lastProviderStamp, now))
  {
    m_lastProviderStamp = stamp;
    m_locationRetry.start(kLocationRetryMs);
  }
  if (!positioning::Fresh(stamp, now, positioning::kMapAgeMs) ||
      !positioning::Measured(accuracy, positioning::kPlanningAccuracyM))
  {
    ShowApproximateLocation(info, now);
    if (positioning::Measured(accuracy, positioning::kPlanningAccuracyM))
      m_routing->OnPlanningPositionAvailable();
    return;
  }

  auto const maxAge = m_preciseLocation ? positioning::kGuidanceAgeMs : positioning::kMapAgeMs;
  bool const precise = positioning::Measured(accuracy, positioning::kGuidanceAccuracyM);
  bool const keepBetter = !m_locationLost && !precise &&
      positioning::Measured(m_transitPosition.value("accuracy").toDouble(), positioning::kGuidanceAccuracyM) &&
      positioning::Fresh(m_lastLocationStamp, now, positioning::kGuidanceAgeMs);
  if (!m_liveLocation || !positioning::Measured(accuracy, positioning::kMapAccuracyM) || age >= maxAge || keepBetter)
  {
    auto const previous = m_planningPosition.value("received").toDouble();
    if (!positioning::Newer(stamp, std::max(previous, m_lastLocationStamp), now))
    {
      ShowApproximateLocation(info, now);
      return;
    }
    SetLocationUnavailable(false);
    m_planningPosition = QVariantMap{{"lat", info.m_latitude}, {"lon", info.m_longitude},
                                    {"accuracy", accuracy}, {"received", stamp},
                                    {"simulated", false}, {"planningOnly", true}};
    if (!m_liveLocation && positioning::Measured(accuracy, positioning::kMapAccuracyM))
    {
      m_planningRequest.start(1000);
    }
    emit transitPositionChanged();
    ShowApproximateLocation(info, now);
    m_routing->OnPlanningPositionAvailable();
    return;
  }

  auto const previousAccuracy = m_transitPosition.value("accuracy").toDouble();
  // GeoClue timestamps have one-second resolution. A network response
  // can race ahead of the satellite observation from the same interval.
  bool const refined = m_monitor->Refines(stamp, accuracy, m_lastLocationStamp, previousAccuracy, now);
  if (!refined && !positioning::Newer(stamp, m_lastLocationStamp, now))
    return;
  if (m_locationLost || (precise && previousAccuracy > positioning::kGuidanceAccuracyM))
  {
    if (precise)
      LOG(LINFO, ("Street-level location received"));
    else
      LOG(LINFO, ("Neighbourhood location received"));
  }
  SetLocationUnavailable(false);
  ClearApproximateLocation();
  bool const centerOnFix = now < m_locateDeadlineMs && !m_inBackground && !m_preciseLocation;
  m_locateDeadlineMs = 0;
  if (!m_preciseLocation)
    m_locationService->SetInterval(precise ? kMapIntervalMs : kGuidanceIntervalMs);
  m_locationRetryDelayMs = kLocationRetryMs;
  m_locationRetry.start(kLocationRetryMs);
  m_lastLocationStamp = stamp;
  m_locationExpiry.start(static_cast<int>(std::ceil(maxAge - std::max(0.0, age))));
  auto fix = info;
  if (!precise || !std::isfinite(fix.m_speed))
    fix.m_speed = -1;
  if (!precise || !std::isfinite(fix.m_bearing) || fix.m_bearing > 360)
    fix.m_bearing = -1;
  if (!std::isfinite(fix.m_altitude))
  {
    fix.m_altitude = 0;
    fix.m_verticalAccuracy = -1;
  }
  if (!std::isfinite(fix.m_verticalAccuracy))
    fix.m_verticalAccuracy = -1;
  m_monitor->Accepted(source, fix.m_latitude, fix.m_longitude, stamp, accuracy, now);
  UpdateLocation(fix);
  if (centerOnFix)
    m_framework.SetViewportCenter(mercator::FromLatLon(fix.m_latitude, fix.m_longitude), -1);
}

void MapItem::ShowApproximateLocation(location::GpsInfo const & info, double now)
{
  // Retain a local planning estimate separately from the live navigation position.
  if (!m_locationLost || m_locationUnavailable || !m_liveLocation || m_inBackground)
    return;

  auto const stamp = info.m_timestamp * 1000.0;
  auto const accuracy = info.m_horizontalAccuracy;
  bool const local = positioning::Measured(accuracy, positioning::kPlanningAccuracyM);
  auto const lifetime = local ? positioning::kLastKnownAgeMs : positioning::kMapAgeMs;
  if (!positioning::Fresh(stamp, now, lifetime) || accuracy > positioning::kCoarsePreviewAccuracyM)
    return;

  auto & preview = local ? m_approximateLocation : m_coarsePreview;
  if (preview)
  {
    auto const previous = preview->m_timestamp * 1000.0;
    auto const previousAccuracy = preview->m_horizontalAccuracy;
    // Keep the marker and the provisional origin on the same measurement.
    bool const eligible = positioning::CanStartFromEstimate(stamp, accuracy, now);
    bool const wasEligible = positioning::CanStartFromEstimate(previous, previousAccuracy, now);
    if (wasEligible && !eligible)
      return;
    auto constexpr limit = positioning::kCoarsePreviewAccuracyM;
    bool const refined = stamp == previous && positioning::Measured(accuracy, limit) &&
        (!positioning::Measured(previousAccuracy, limit) || accuracy < previousAccuracy);
    if (!positioning::Newer(stamp, previous, now) && !refined && !(eligible && !wasEligible))
      return;
  }
  if (!ApproximateLocation())
    LOG(LINFO, ("Approximate location fix received"));

  preview = info;
  RefreshApproximateLocation();
}

location::GpsInfo const * MapItem::ApproximateLocation() const
{
  // Keep the usable city-level hint when the provider supplies only a broad area.
  return m_approximateLocation ? &*m_approximateLocation : m_coarsePreview ? &*m_coarsePreview : nullptr;
}

void MapItem::RefreshApproximateLocation()
{
  auto const now = QDateTime::currentMSecsSinceEpoch();
  if (m_approximateLocation &&
      !positioning::Fresh(m_approximateLocation->m_timestamp * 1000.0, now, positioning::kLastKnownAgeMs))
    m_approximateLocation.reset();
  if (m_coarsePreview &&
      !positioning::Fresh(m_coarsePreview->m_timestamp * 1000.0, now, positioning::kMapAgeMs))
    m_coarsePreview.reset();

  QString label;
  if (auto const * preview = ApproximateLocation())
  {
    auto const stamp = preview->m_timestamp * 1000.0;
    bool const cached = !positioning::Fresh(stamp, now, positioning::kMapAgeMs);
    auto const lifetime = cached ? positioning::kLastKnownAgeMs : positioning::kMapAgeMs;
    m_approximateExpiry.start(static_cast<int>(std::ceil(lifetime - std::max(0.0, now - stamp))));
    label = Localized(cached ? "cmf_location_last_known_label" : "cmf_location_approximate_label");
  }
  else
  {
    m_approximateExpiry.stop();
  }
  if (std::exchange(m_approximatePositionLabel, label) != label)
    emit approximatePositionLabelChanged();
  UpdateApproximatePositionPixel();
  CenterOnApproximateLocation();
}

void MapItem::ClearApproximateLocation()
{
  m_approximateLocation.reset();
  m_coarsePreview.reset();
  RefreshApproximateLocation();
}

void MapItem::UpdateApproximatePositionPixel()
{
  auto const * preview = ApproximateLocation();
  QPointF const pixel = preview ? ProjectMapPoint(mercator::FromLatLon(preview->m_latitude, preview->m_longitude))
                                : QPointF{-1, -1};
  if (m_approximatePositionPixel != pixel)
  {
    m_approximatePositionPixel = pixel;
    emit approximatePositionPixelChanged();
  }
}

void MapItem::CenterOnApproximateLocation()
{
  auto const now = QDateTime::currentMSecsSinceEpoch();
  auto const * preview = ApproximateLocation();
  if (now >= m_locateDeadlineMs || m_previewCentered || !preview || !m_locationLost ||
      m_locationUnavailable || !m_liveLocation || m_preciseLocation)
    return;

  bool const local = positioning::Measured(preview->m_horizontalAccuracy, positioning::kPlanningAccuracyM);
  auto const lifetime = local ? positioning::kLastKnownAgeMs : positioning::kMapAgeMs;
  if (!positioning::Fresh(preview->m_timestamp * 1000.0, now, lifetime))
    return;
  m_framework.SetViewportCenter(mercator::FromLatLon(preview->m_latitude, preview->m_longitude), local ? 12 : 9);
  m_previewCentered = true;
  LOG(LINFO, ("Centred map on an approximate position"));
}

void MapItem::setSimulatingLocation(bool simulating)
{
  if (simulating == simulatingLocation())
    return;
  if (simulating)
  {
    m_simulatedPoint = m_framework.GetCurrentPosition().value_or(m_framework.GetViewportCenter());
    m_simulatedRouteSize = 0;
    m_simulationTimer.start();
    m_locationExpiry.stop();
    m_locateDeadlineMs = 0;
    ClearApproximateLocation();
    m_planningRequest.stop();
    UpdateLocationService();
    SimulateLocation();
  }
  else
  {
    m_simulationTimer.stop();
    InvalidateLocation();
    UpdateLocationService();
  }
  emit simulatingLocationChanged();
}

void MapItem::SimulateLocation()
{
  auto & manager = m_framework.GetRoutingManager();
  double speed = 0;
  double bearing = -1;
  if (manager.IsRouteBuilt())
  {
    auto const & points = manager.GetRoutePolyline().GetPolyline().GetPoints();
    if (points.size() != m_simulatedRouteSize || points.front() != m_simulatedRouteStart)
    {
      m_simulatedRouteSize = points.size();
      m_simulatedRouteStart = points.front();
      m_simulatedDistance = 0;
    }
    if (manager.IsRoutingFollowing())
    {
      switch (manager.GetCurrentRouterType())
      {
      case routing::RouterType::Pedestrian: speed = 1.5; break;
      case routing::RouterType::Bicycle: speed = 5; break;
      default: speed = 15;
      }
      m_simulatedDistance += speed * m_simulationTimer.interval() / 1000.0;
    }
    // Stops at the finish.
    double left = m_simulatedDistance;
    m_simulatedPoint = points.back();
    for (size_t i = 1; i < points.size(); ++i)
    {
      double const length = mercator::DistanceOnEarth(points[i - 1], points[i]);
      if (length <= 0)
        continue;
      if (left <= length)
      {
        m_simulatedPoint = points[i - 1] + (points[i] - points[i - 1]) * (left / length);
        auto const d = points[i] - points[i - 1];
        bearing = math::RadToDeg(ang::AngleIn2PI(std::atan2(d.x, d.y)));
        break;
      }
      left -= length;
    }
  }

  location::GpsInfo info;
  info.m_source = location::EUser;
  info.m_latitude = mercator::YToLat(m_simulatedPoint.y);
  info.m_longitude = mercator::XToLon(m_simulatedPoint.x);
  info.m_horizontalAccuracy = 5;
  info.m_timestamp = QDateTime::currentMSecsSinceEpoch() / 1000.0;
  if (speed > 0)
  {
    info.m_speed = speed;
    info.m_bearing = bearing;
  }
  UpdateLocation(info);
}

void MapItem::UpdateLocation(location::GpsInfo const & info)
{
  m_transitPosition = QVariantMap{{"lat", info.m_latitude}, {"lon", info.m_longitude},
                                  {"accuracy", info.m_horizontalAccuracy}, {"received", info.m_timestamp * 1000.0},
                                  {"callbackEpoch", static_cast<double>(QDateTime::currentMSecsSinceEpoch())},
                                  {"simulated", simulatingLocation()}};
  emit transitPositionChanged();
  m_locationErrorShown = false;
  if (std::exchange(m_locationLost, false))
    emit locationLostChanged();
  // The Qt location service gives the vertical accuracy with the altitude.
  m_hasAltitude = info.HasVerticalAccuracy();
  m_altitude = info.m_altitude;
  m_speed = info.m_speed;
  // The cover shows it while the app is put aside; the address lookup needn't follow every fix.
  if (m_inBackground && QDateTime::currentMSecsSinceEpoch() - m_positionInfoMs > 10000)
    UpdatePositionInfo();
  if (simulatingLocation() || positioning::Measured(info.m_horizontalAccuracy, positioning::kGuidanceAccuracyM))
  {
    // Replace the estimated route before forwarding the first precise point.
    // In particular, never match it to a turn on the provisional geometry.
    if (m_routing->navigating())
      m_routing->RefreshAreaStart();
    m_framework.OnLocationUpdate(info);
    GpsTracker::Instance().OnLocationUpdated(info);
  }
  else
  {
    m_framework.GetRoutingManager().ShowUnmatchedPosition(info);
  }
  m_placePage->UpdateDistance();
  m_placePage->UpdateMyPosition(m_hasAltitude, info.m_altitude, info.m_speed);
  // Do not wait for the renderer to send a false-to-true edge. A fix
  // can arrive while a route is being built or the map is already visible.
  if (!m_routing->navigating())
    m_routing->OnPositionFound();
  else
    m_routing->UpdateNavigation(info.m_speed);
}

void MapItem::OnUserPositionChanged(bool hasPosition)
{
  bool const found = hasPosition && !m_hasPosition;
  m_hasPosition = hasPosition;
  if (!found)
    return;
  emit BookmarksNotifier::Instance().positionFound();
  m_routing->OnPositionFound();
}

bool MapItem::trackRecording() const
{
  return m_framework.IsTrackRecordingEnabled();
}

void MapItem::startTrackRecording()
{
  m_framework.StartTrackRecording();
  UpdateLocationService();
  WatchRecording();
  emit trackRecordingChanged();
}

void MapItem::stopTrackRecording()
{
  m_framework.SetTrackRecordingUpdateHandler(nullptr);
  m_framework.StopTrackRecording();
  UpdateLocationService();
  emit trackRecordingChanged();
}

bool MapItem::saveAndStopTrackRecording()
{
  // Stopping discards the recording.
  bool const saved = !m_framework.IsTrackRecordingEmpty();
  if (saved)
    m_framework.SaveTrackRecordingWithName({});
  stopTrackRecording();
  return saved;
}

void MapItem::WatchRecording()
{
  if (!m_framework.IsTrackRecordingEnabled())
    return;
  // Called on the GUI thread with every recorded point, and right away. SafeCallback posts a copy of the
  // handler, which can run after this item is gone.
  m_framework.SetTrackRecordingUpdateHandler([self = QPointer<MapItem>(this), this](TrackStatistics const & stats)
  {
    if (!self)
      return;
    m_recordingSummary = JoinDetails(
        {QString::fromStdString(stats.GetFormattedLength()), FormatDuration(static_cast<long>(stats.m_duration))});
    m_recordingElevation.clear();
    if (!m_framework.IsTrackRecordingEmpty())
    {
      m_recordingElevation =
          ElevationChart(Framework::GetTrackRecordingElevationInfo(), stats.m_minElevation, stats.m_maxElevation);
    }
    emit recordingStatsChanged();
  });
}

QString MapItem::myPositionShareText() const
{
  auto const position = m_framework.GetCurrentPosition();
  if (!position)
    return {};
  return ShareText(mercator::ToLatLon(*position), m_framework.GetDrawScale(), {}, true /* myPosition */);
}

void MapItem::startChoosingPosition(bool business)
{
  std::optional<m2::PointD> position;
  if (m_framework.HasPlacePageInfo())
    position = m_framework.GetCurrentPlacePageInfo().GetMercator();
  m_placePage->close();
  m_framework.BlockTapEvents(true);
  m_framework.EnableChoosePositionMode(true, business /* enableBounds */, position ? &*position : nullptr);
  m_choosingPosition = true;
  emit choosingPositionChanged();
}

void MapItem::stopChoosingPosition()
{
  if (!m_choosingPosition)
    return;
  m_framework.EnableChoosePositionMode(false, false /* enableBounds */, nullptr);
  m_framework.BlockTapEvents(false);
  m_choosingPosition = false;
  emit choosingPositionChanged();
}

QVariantList MapItem::confirmChosenPosition(bool requireMaps)
{
  // Taken now: the viewport can still move while the category is picked.
  auto const center = m_framework.GetViewportCenter();
  if (requireMaps &&
      !storage::IsPointCoveredByDownloadedMaps(center, m_framework.GetStorage(), m_framework.GetCountryInfoGetter()))
    return {};
  stopChoosingPosition();
  auto const latLon = mercator::ToLatLon(center);
  return {latLon.m_lat, latLon.m_lon};
}

void MapItem::OnCurrentCountryChanged(std::string const & countryId)
{
  m_currentCountryId = countryId;
  UpdateCurrentCountry();

  // Auto-download only on Wi-Fi, in that region and with enough space.
  if (countryId.empty() || !AppSettings::IsAutoDownloadEnabled())
    return;
  auto & storage = m_framework.GetStorage();
  if (MapAttrs(storage, countryId).m_status != storage::NodeStatus::NotDownloaded)
    return;
  auto const position = m_framework.GetCurrentPosition();
  if (!position || m_framework.GetCountryInfoGetter().GetRegionCountryId(*position) != countryId)
    return;
  if (!AppSettings::IsOnWifi())
    return;
  if (storage::IsEnoughSpaceForDownload(countryId, storage))
    storage.DownloadNode(countryId);
}

QVariantMap MapItem::mapToUpdateForEditing() const
{
  auto const center = m_framework.GetViewportCenter();
  if (m_framework.CanEditMapForPosition(center))
    return {};
  auto const country =
      MissingMapInfo(m_framework.GetStorage(), m_framework.GetCountryInfoGetter().GetRegionCountryId(center), true);
  return country.value("outdated").toBool() ? country : QVariantMap();
}

void MapItem::downloadMap(QString const & countryId)
{
  DownloadMap(m_framework.GetStorage(), countryId.toStdString());
}

bool MapItem::isolinesNeedZoom() const
{
  auto const & manager = m_framework.GetIsolinesManager();
  return !manager.IsVisible() && manager.GetState() == IsolinesManager::IsolinesState::Enabled;
}

void MapItem::UpdatePositionInfo()
{
  m_positionInfoMs = QDateTime::currentMSecsSinceEpoch();
  QVariantMap info;
  auto const position = m_locationLost ? std::nullopt : m_framework.GetCurrentPosition();
  if (position)
  {
    auto const latLon = mercator::ToLatLon(*position);
    info["address"] = QString::fromStdString(m_framework.GetAddressAtPoint(*position).FormatAddress());
    info["coordinates"] = FormatLatLon(latLon.m_lat, latLon.m_lon);
    if (m_hasAltitude)
      info["altitude"] = FormatAltitude(m_altitude);
    if (m_speed > kMinShownSpeed)
      info["speed"] = FormatSpeed(m_speed);
  }
  if (info != m_positionInfo)
  {
    m_positionInfo = info;
    emit positionInfoChanged();
  }
}

void MapItem::UpdateCurrentCountry()
{
  auto const country = MissingMapInfo(m_framework.GetStorage(), m_currentCountryId);
  if (country != m_currentCountry)
  {
    m_currentCountry = country;
    emit currentCountryChanged();
  }
}

void MapItem::cancelMap(QString const & countryId)
{
  m_framework.GetStorage().CancelDownloadNode(countryId.toStdString());
}

void MapItem::OnCompassReading()
{
  auto const * reading = m_compass->reading();
  if (!m_contextFactory || !reading || !window() || !window()->screen())
    return;

  // The azimuth is measured at the top of the device, so turn it with the UI. Magnetic declination is not
  // corrected.
  QScreen const * screen = window()->screen();
  int const rotation = screen->angleBetween(screen->nativeOrientation(), window()->contentOrientation());
  location::CompassInfo info;
  info.m_bearing = ang::AngleIn2PI(math::DegToRad(static_cast<double>(reading->azimuth() + rotation)));
  m_framework.OnCompassUpdate(info);
  m_placePage->SetNorth(info.m_bearing);

  // Warn once per session. Sensors without a calibration level report zero.
  auto const calibration = reading->calibrationLevel();
  if (calibration > 0 && calibration < kCalibrationRecommended && !std::exchange(m_calibrationShown, true))
  {
    emit notice(Localized(calibration < kCalibrationRequired ? "compass_calibration_required"
                                                             : "compass_calibration_recommended"));
  }
}

void MapItem::OnWindowChanged(QQuickWindow * window)
{
  disconnect(m_windowVisibilityConnection);
  if (!window)
    return;

  m_windowVisibilityConnection = connect(window, &QWindow::visibilityChanged, this, [this]
  {
    OnApplicationStateChanged(qGuiApp->applicationState());
  });
  if (m_contextFactory)
    OnApplicationStateChanged(qGuiApp->applicationState());
  else
    CreateEngine();
}

void MapItem::OnApplicationStateChanged(Qt::ApplicationState state)
{
  if (!m_contextFactory || !window())
    return;

  // System overlays can temporarily take focus while the map is still on screen.
  // Only release the renderer once the window is actually put aside.
  auto const visibility = window()->visibility();
  bool const inBackground = state == Qt::ApplicationHidden || state == Qt::ApplicationSuspended ||
                            visibility == QWindow::Hidden || visibility == QWindow::Minimized;
  if (inBackground == m_inBackground)
    return;

  m_inBackground = inBackground;
  LOG(LINFO, (inBackground ? "Entering background" : "Entering foreground"));
  if (inBackground)
  {
    // Keep an existing request through quick app switches so GeoClue can finish acquiring a fix.
    if (m_liveLocation)
      m_locationGrace.start(kBackgroundLocationGraceMs);
    m_planningRequest.stop();
    m_locateDeadlineMs = 0;
    // Keep an unexpired planning estimate through brief focus changes.
    UpdatePositionInfo();
    UpdateLocationService();
    m_framework.SetRenderingDisabled(false /* destroySurface */);
    m_framework.EnterBackground();
  }
  else
  {
    m_locationGrace.stop();
    m_framework.EnterForeground();
    m_framework.SetRenderingEnabled();
    if (!m_locationLost && !simulatingLocation() && !positioning::Fresh(m_lastLocationStamp,
        QDateTime::currentMSecsSinceEpoch(), m_preciseLocation ? positioning::kGuidanceAgeMs : positioning::kMapAgeMs))
      InvalidateLocation();
    if (m_locationActive && m_locationUnavailable)
    {
      m_locationRetryDelayMs = kLocationInitialRetryMs;
      ReconnectLocation();
    }
    else if (m_locationActive && m_locationLost)
    {
      if (m_journeyEstimate)
        ShowApproximateLocation(*m_journeyEstimate, QDateTime::currentMSecsSinceEpoch());
      m_locationService->PreferSatellite();
    }
    UpdateLocationService();
  }
}

void MapItem::CreateEngine()
{
  if (m_contextFactory || !window() || width() <= 0 || height() <= 0)
    return;

  QOpenGLContext * shareContext = QOpenGLContext::globalShareContext();
  CHECK(shareContext, ("Qt::AA_ShareOpenGLContexts must be set before the application is created"));

  QScreen * screen = window()->screen();
  qreal const dpi = screen ? screen->physicalDotsPerInch() : 0;
  // Android's density scale: 160 dpi is 1.
  m_visualScale = dpi > 0 ? std::clamp(dpi / 160.0, df::VisualParams::kMdpiScale, df::kMaxVisualScale) : 2.0;
  LOG(LINFO, ("Screen DPI:", dpi, "visual scale:", m_visualScale));

  // The screen size only changes on rotation, so the framebuffers needn't be rounded up.
  m_contextFactory = std::make_unique<qt::common::QtOGLContextFactory>(shareContext, true /* exactSize */);
  // Redraws only for new frames: drape renders on its own threads and idles when nothing changes.
  m_contextFactory->SetPresentListener([this] {
    QMetaObject::invokeMethod(this, "OnMapFramePresented", Qt::QueuedConnection);
  });

  Framework::DrapeCreationParams p;
  p.m_apiVersion = dp::ApiVersion::OpenGLES3;
  p.m_surfaceWidth = static_cast<int>(width());
  p.m_surfaceHeight = static_cast<int>(height());
  p.m_visualScale = static_cast<float>(m_visualScale);

  m_skin = std::make_unique<gui::Skin>(gui::ResolveGuiSkinFile("default"), m_visualScale);
  m_skin->Resize(p.m_surfaceWidth, p.m_surfaceHeight);
  m_skin->ForEach([&p](gui::EWidget widget, gui::Position const & pos) { p.m_widgetsInitInfo[widget] = pos; });

  m_framework.SetMyPositionModeListener([this](location::EMyPositionMode mode, bool /* routingActive */)
  { OnMyPositionModeChanged(mode); });
  m_framework.SetUserPositionListener([this](bool hasPosition) { OnUserPositionChanged(hasPosition); });
  m_framework.GetIsolinesManager().SetStateListener([this](IsolinesManager::IsolinesState state)
  {
    GetPlatform().RunTask(Platform::Thread::Gui, [self = QPointer<MapItem>(this), state]
    {
      if (!self)
        return;
      if (state == IsolinesManager::IsolinesState::NoData)
        emit self->notice(Localized("isolines_location_error_dialog"));
      else if (state == IsolinesManager::IsolinesState::ExpiredData)
        emit self->isolinesNeedMaps();
    });
  });
  m_framework.SetCurrentCountryChangedListener([this](storage::CountryId const & countryId)
  { OnCurrentCountryChanged(countryId); });
  m_framework.CreateDrapeEngine(make_ref(m_contextFactory), std::move(p));
  // A recording goes on after a restart.
  WatchRecording();
  m_framework.EnterForeground();
  m_contextFactory->WaitForInitialization(nullptr);
  UpdateWidgetLayout();
  UpdateVisibleViewport();
  // While navigating, the arrow sits just above the visible viewport, which already ends at the navigation panel,
  // as Android's offset of the panel height does; the default offset is too high on short landscape screens.
  m_framework.UpdateMyPositionRoutingOffset(false /* useDefault */, 0);

  OnApplicationStateChanged(qGuiApp->applicationState());
  // Position acquisition does not depend on the renderer's restored follow mode.
  if (m_myPositionMode == location::NotFollowNoPosition)
  {
    m_keepMapLocation = true;
    if (!m_inBackground && m_locateDeadlineMs == 0)
      m_locateDeadlineMs = QDateTime::currentMSecsSinceEpoch() + kSatelliteColdStartMs;
    m_framework.StartPendingPositionMode();
  }
  UpdateLocationService();
  emit engineCreated();
}

void MapItem::Resize(int width, int height)
{
  m_framework.OnSize(width, height);
  if (!m_skin)
    return;

  m_skin->Resize(width, height);
  UpdateWidgetLayout();
  UpdateVisibleViewport();
}

void MapItem::setViewportBottomInset(qreal inset)
{
  if (inset == m_viewportBottomInset)
    return;
  m_viewportBottomInset = inset;
  emit viewportBottomInsetChanged();
  UpdateVisibleViewport();
}

void MapItem::setViewportTopInset(qreal inset)
{
  if (inset == m_viewportTopInset) return;
  m_viewportTopInset = inset;
  emit viewportTopInsetChanged();
  UpdateVisibleViewport();
}

void MapItem::setViewportLeftInset(qreal inset)
{
  if (inset == m_viewportLeftInset)
    return;
  m_viewportLeftInset = inset;
  emit viewportLeftInsetChanged();
  UpdateVisibleViewport();
}

void MapItem::setLeftInset(qreal inset)
{
  if (inset == m_leftInset)
    return;
  m_leftInset = inset;
  emit horizontalInsetsChanged();
  UpdateVisibleViewport();
  if (m_skin)
    UpdateWidgetLayout();
}

void MapItem::setRightInset(qreal inset)
{
  if (inset == m_rightInset)
    return;
  m_rightInset = inset;
  emit horizontalInsetsChanged();
  UpdateVisibleViewport();
  if (m_skin)
    UpdateWidgetLayout();
}

void MapItem::UpdateVisibleViewport()
{
  // Ignored by the framework until the drape engine exists.
  double const bottom = std::max<double>(1.0, height() - m_viewportBottomInset);
  double const left = m_leftInset + m_viewportLeftInset;
  double const right = std::max<double>(left + 1.0, width() - m_rightInset);
  double const top = std::clamp<double>(m_viewportTopInset, 0.0, std::max(0.0, bottom - 120.0));
  m_framework.SetVisibleViewport(m2::RectD(left, top, right, bottom));
}

void MapItem::setBottomWidgetsOffset(qreal offset)
{
  if (offset == m_bottomWidgetsOffset)
    return;
  m_bottomWidgetsOffset = offset;
  emit bottomWidgetsOffsetChanged();
  if (m_skin)
    UpdateWidgetLayout();
}

void MapItem::setTopWidgetsOffset(qreal offset)
{
  if (offset == m_topWidgetsOffset)
    return;
  m_topWidgetsOffset = offset;
  emit topWidgetsOffsetChanged();
  if (m_skin)
    UpdateWidgetLayout();
}

void MapItem::UpdateWidgetLayout()
{
  gui::TWidgetsLayoutInfo layout;
  m_skin->ForEach([&layout](gui::EWidget w, gui::Position const & pos) { layout[w] = pos.m_pixelPivot; });
  // Both are anchored to the bottom left corner; the ruler sits a little above the attribution.
  double const offset = m_bottomWidgetsOffset;
  layout[gui::WIDGET_RULER].y -= offset + 8 * m_visualScale;
  layout[gui::WIDGET_COPYRIGHT].y -= offset;
  layout[gui::WIDGET_RULER].x += m_leftInset;
  layout[gui::WIDGET_COPYRIGHT].x += m_leftInset;
  // The Android margin_compass plus nav_frame_padding from the right and margin_compass_top below the top
  // controls; the offset already includes the padding.
  bool const landscape = width() > height();
  layout[gui::WIDGET_COMPASS] = m2::PointD(width() - m_rightInset - (24 + 8) * m_visualScale,
                                           m_topWidgetsOffset + (landscape ? 20 : 26) * m_visualScale);
  m_framework.SetWidgetLayout(std::move(layout));
}

void MapItem::geometryChanged(QRectF const & newGeometry, QRectF const & oldGeometry)
{
  QQuickItem::geometryChanged(newGeometry, oldGeometry);
  if (newGeometry.size() == oldGeometry.size())
    return;

  if (m_contextFactory)
    Resize(static_cast<int>(newGeometry.width()), static_cast<int>(newGeometry.height()));
  else
    CreateEngine();
}

QSGNode * MapItem::updatePaintNode(QSGNode * oldNode, UpdatePaintNodeData *)
{
  if (!m_contextFactory || !m_contextFactory->AcquireFrame())
    return oldNode;

  GLuint const textureId = m_contextFactory->GetTextureHandle();
  QRectF const & texRect = m_contextFactory->GetTexRect();
  if (textureId == 0 || texRect.width() <= 0 || texRect.height() <= 0)
    return oldNode;

  auto * node = static_cast<MapTextureNode *>(oldNode);
  if (!node)
    node = new MapTextureNode();

  QSize const usedSize(static_cast<int>(width()), static_cast<int>(height()));
  QSize const textureSize(qRound(usedSize.width() / texRect.width()), qRound(usedSize.height() / texRect.height()));
  node->Update(window(), textureId, textureSize, usedSize);
  node->setRect(boundingRect());
  return node;
}

void MapItem::touchEvent(QTouchEvent * event)
{
  if (!m_contextFactory)
    return;

  if (event->type() == QEvent::TouchBegin)
    m_locateDeadlineMs = 0;
  if (event->type() == QEvent::TouchCancel)
  {
    m_transitTapCandidate = false;
    CancelTouch();
    return;
  }

  auto const & points = event->touchPoints();
  if (points.isEmpty())
    return;

  if (event->type() == QEvent::TouchBegin)
  {
    m_transitTapCandidate = m_transitPickEnabled && points.size() == 1;
    m_transitPress = points.front().pos();
  }
  if (points.size() != 1 || (points.front().pos() - m_transitPress).manhattanLength() > 14)
    m_transitTapCandidate = false;
  if (event->type() == QEvent::TouchEnd)
  {
    bool const picked = m_transitTapCandidate && PickTransitRoute(points.front().pos());
    m_transitTapCandidate = false;
    if (picked)
    {
      CancelTouch();
      event->accept();
      return;
    }
  }
  df::TouchEvent touchEvent;
  // The fingers still down, to end the gesture with when it is cancelled.
  df::TouchEvent held;
  bool hasHeld = false;
  for (int i = 0; i < points.size() && i < 2; ++i)
  {
    df::Touch touch;
    touch.m_id = points[i].id();
    touch.m_location = m2::PointD(points[i].pos().x(), points[i].pos().y());
    if (i == 0)
      touchEvent.SetFirstTouch(touch);
    else
      touchEvent.SetSecondTouch(touch);
    if (points[i].state() == Qt::TouchPointReleased)
      continue;
    if (hasHeld)
      held.SetSecondTouch(touch);
    else
      held.SetFirstTouch(touch);
    hasHeld = true;
  }

  // The core expects the finger that changed, as from an Android MotionEvent.
  uint8_t maskedPointer = df::TouchEvent::INVALID_MASKED_POINTER;
  df::TouchEvent::ETouchType type = df::TouchEvent::TOUCH_MOVE;
  for (int i = 0; i < points.size() && i < 2; ++i)
  {
    if (points[i].state() == Qt::TouchPointPressed)
    {
      type = df::TouchEvent::TOUCH_DOWN;
      maskedPointer = static_cast<uint8_t>(i);
    }
    else if (points[i].state() == Qt::TouchPointReleased)
    {
      type = df::TouchEvent::TOUCH_UP;
      maskedPointer = static_cast<uint8_t>(i);
    }
  }
  touchEvent.SetTouchType(type);
  touchEvent.SetFirstMaskedPointer(maskedPointer);
  m_framework.TouchEvent(touchEvent);
  m_heldTouches = held;
  m_touchActive = hasHeld;
  event->accept();
}

void MapItem::CancelTouch()
{
  if (!m_contextFactory || !m_touchActive)
    return;
  m_touchActive = false;
  m_heldTouches.SetTouchType(df::TouchEvent::TOUCH_CANCEL);
  m_framework.TouchEvent(m_heldTouches);
}

// A Silica flickable or the page stack can take the grab in the middle of a gesture.
void MapItem::touchUngrabEvent()
{
  m_transitTapCandidate = false;
  CancelTouch();
}

void MapItem::mouseUngrabEvent()
{
  m_transitTapCandidate = false;
  CancelTouch();
}

void MapItem::SendMouseTouch(QMouseEvent * event, df::TouchEvent::ETouchType touchType)
{
  if (!m_contextFactory)
    return;

  df::Touch touch;
  touch.m_id = 0;
  touch.m_location = m2::PointD(event->localPos().x(), event->localPos().y());

  df::TouchEvent touchEvent;
  touchEvent.SetTouchType(touchType);
  touchEvent.SetFirstTouch(touch);
  m_framework.TouchEvent(touchEvent);
  m_heldTouches = touchEvent;
  m_touchActive = touchType != df::TouchEvent::TOUCH_UP;
  event->accept();
}

void MapItem::mousePressEvent(QMouseEvent * event)
{
  m_locateDeadlineMs = 0;
  m_transitTapCandidate = m_transitPickEnabled;
  m_transitPress = event->localPos();
  SendMouseTouch(event, df::TouchEvent::TOUCH_DOWN);
}

void MapItem::mouseMoveEvent(QMouseEvent * event)
{
  if ((event->localPos() - m_transitPress).manhattanLength() > 14)
    m_transitTapCandidate = false;
  SendMouseTouch(event, df::TouchEvent::TOUCH_MOVE);
}

void MapItem::mouseReleaseEvent(QMouseEvent * event)
{
  bool const picked = m_transitTapCandidate && (event->localPos() - m_transitPress).manhattanLength() <= 14 &&
                      PickTransitRoute(event->localPos());
  m_transitTapCandidate = false;
  if (picked)
  {
    CancelTouch();
    event->accept();
    return;
  }
  SendMouseTouch(event, df::TouchEvent::TOUCH_UP);
}
}  // namespace sailfish
