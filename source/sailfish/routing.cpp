// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include "sailfish/routing.hpp"

#include "sailfish/app_settings.hpp"
#include "sailfish/countries_model.hpp"
#include "sailfish/elevation.hpp"
#include "sailfish/helpers.hpp"
#include "sailfish/location_policy.hpp"
#include "sailfish/voice_guide.hpp"
#include "sailfish/neural_voice.hpp"
#include "sailfish/voice_packs.hpp"
#include "sailfish/route_order.hpp"

#include "map/elevation_info.hpp"
#include "map/framework.hpp"
#include "map/place_page_info.hpp"
#include "map/routing_manager.hpp"
#include "map/routing_mark.hpp"
#include "map/transit/transit_display.hpp"

#include "routing/following_info.hpp"
#include "routing/lanes/lane_info.hpp"
#include "routing/route_step.hpp"
#include "routing/router.hpp"
#include "routing/routing_callbacks.hpp"
#include "routing/routing_options.hpp"
#include "routing/turns.hpp"

#include "drape_frontend/drape_engine.hpp"

#include "platform/distance.hpp"
#include "i18n/get_text_by_id.hpp"
#include "platform/languages.hpp"
#include "platform/localization.hpp"
#include "platform/atlasfish_language.hpp"
#include "platform/measurement_utils.hpp"
#include "platform/preferred_languages.hpp"
#include "platform/settings.hpp"

#include "storage/storage.hpp"

#include "geometry/mercator.hpp"

#include "base/assert.hpp"
#include "base/logging.hpp"
#include "base/sunrise_sunset.hpp"

#include <QColor>
#include <QDateTime>
#include <QGuiApplication>
#include <QPointer>
#include <QVariantMap>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include <sailfishapp.h>

namespace sailfish
{
namespace
{
using routing::RouterResultCode;
using routing::RoutingOptions;

static_assert(Routing::Vehicle == static_cast<int>(routing::RouterType::Vehicle));
static_assert(Routing::Pedestrian == static_cast<int>(routing::RouterType::Pedestrian));
static_assert(Routing::Bicycle == static_cast<int>(routing::RouterType::Bicycle));
static_assert(Routing::Transit == static_cast<int>(routing::RouterType::Transit));
static_assert(Routing::Ruler == static_cast<int>(routing::RouterType::Ruler));
static_assert(Routing::Start == static_cast<int>(RouteMarkType::Start));
static_assert(Routing::Intermediate == static_cast<int>(RouteMarkType::Intermediate));
static_assert(Routing::Finish == static_cast<int>(RouteMarkType::Finish));
static_assert(Routing::Toll == static_cast<int>(RoutingOptions::Toll));
static_assert(Routing::Motorway == static_cast<int>(RoutingOptions::Motorway));
static_assert(Routing::Ferry == static_cast<int>(RoutingOptions::Ferry));
static_assert(Routing::Dirty == static_cast<int>(RoutingOptions::Dirty));

std::string_view constexpr kVoiceEnabledSetting = "SailfishVoiceInstructions";
std::string_view constexpr kDrivingRecoveryTime = "AtlasFishDrivingRecoveryTime";
// Empty for the app language.
std::string_view constexpr kVoiceLanguageSetting = "SailfishVoiceLanguage";
std::string_view constexpr kAnnounceStreetsSetting = "SailfishVoiceStreetNames";
// 0..1, shared with Android.
std::string_view constexpr kVoiceVolumeSetting = "TtsVolume";
// Shared with Android.
std::string_view constexpr kDisclaimerSetting = "IsDisclaimerApproved";

qint64 constexpr kDarkOutsideCheckIntervalMs = 60 * 1000;
qint64 constexpr kDrivingCheckpointIntervalMs = 60 * 1000;
int64_t constexpr kDrivingRecoveryWindowSeconds = 30 * 60;

std::string VoiceSetting(std::string const & language)
{
  return "SailfishSpeechNoteVoice_" + language;
}

QString ArrivalIn(int seconds)
{
  return FormatTime(QTime::currentTime().addSecs(seconds));
}

// Empty for a language without turn notifications.
QString VoiceLanguageName(std::string const & code)
{
  for (auto const & [lang, name] : routing::turns::sound::kLanguageList)
    if (lang == code)
      return ToQString(name);
  return {};
}

// Same icons as TransitStepType on Android, which only has the types of the OpenStreetMap transit in the CoMaps
// maps, up to Monorail. The others come with GTFS transit, which CoMaps marks experimental: buses and trams get the
// glyphs of the CoMaps map symbols, other rail the train and the rest the transit mode icon.
QString TransitIcon(TransitType type)
{
  switch (type)
  {
  case TransitType::IntermediatePoint:
  case TransitType::Pedestrian: return QStringLiteral("ic_20px_route_planning_walk.png");
  case TransitType::Subway: return QStringLiteral("ic_route_planning_metro.svg");
  case TransitType::Monorail: return QStringLiteral("ic_route_planning_monorail.svg");
  case TransitType::Train:
  case TransitType::LightRail:
  case TransitType::Funicular: return QStringLiteral("ic_route_planning_train.svg");
  case TransitType::Tram:
  case TransitType::CableTram: return QStringLiteral("ic_transit_tram.svg");
  case TransitType::Bus:
  case TransitType::Trolleybus: return QStringLiteral("ic_transit_bus.svg");
  default: return QStringLiteral("ic_route_planning_metro_40px.svg");
  }
}

bool IsRoundabout(routing::turns::CarDirection turn)
{
  using routing::turns::CarDirection;
  return turn == CarDirection::EnterRoundAbout || turn == CarDirection::LeaveRoundAbout ||
         turn == CarDirection::StayOnRoundAbout;
}

// The same outline artwork is used on the map, cover and directions list.
QString TurnIcon(routing::turns::CarDirection turn)
{
  using routing::turns::CarDirection;
  switch (turn)
  {
  case CarDirection::TurnRight: return QStringLiteral("ic_turn_right.svg");
  case CarDirection::TurnSharpRight: return QStringLiteral("ic_turn_right_sharp.svg");
  case CarDirection::TurnSlightRight: return QStringLiteral("ic_turn_right_slight.svg");
  case CarDirection::TurnLeft: return QStringLiteral("ic_turn_left.svg");
  case CarDirection::TurnSharpLeft: return QStringLiteral("ic_turn_left_sharp.svg");
  case CarDirection::TurnSlightLeft: return QStringLiteral("ic_turn_left_slight.svg");
  case CarDirection::UTurnLeft: return QStringLiteral("ic_turn_uleft.svg");
  case CarDirection::UTurnRight: return QStringLiteral("ic_turn_uright.svg");
  case CarDirection::EnterRoundAbout:
  case CarDirection::LeaveRoundAbout:
  // The exit number is shown over it, see roundaboutExit.
  case CarDirection::StayOnRoundAbout: return QStringLiteral("ic_turn_round.svg");
  case CarDirection::ReachedYourDestination: return QStringLiteral("ic_turn_finish.svg");
  case CarDirection::ExitHighwayToLeft: return QStringLiteral("ic_exit_highway_to_left.svg");
  case CarDirection::ExitHighwayToRight: return QStringLiteral("ic_exit_highway_to_right.svg");
  default: return QStringLiteral("ic_turn_straight.svg");
  }
}

QString TurnIcon(routing::turns::PedestrianDirection turn)
{
  using routing::turns::PedestrianDirection;
  switch (turn)
  {
  case PedestrianDirection::TurnRight: return QStringLiteral("ic_turn_right.svg");
  case PedestrianDirection::TurnLeft: return QStringLiteral("ic_turn_left.svg");
  case PedestrianDirection::ReachedYourDestination: return QStringLiteral("ic_turn_finish.svg");
  default: return QStringLiteral("ic_turn_straight.svg");
  }
}

// Lane guidance reuses the turn artwork.
QString LaneIcon(routing::turns::lanes::LaneWay way)
{
  using routing::turns::lanes::LaneWay;
  switch (way)
  {
  case LaneWay::ReverseLeft: return QStringLiteral("ic_turn_uleft.svg");
  case LaneWay::SharpLeft: return QStringLiteral("ic_turn_left_sharp.svg");
  case LaneWay::Left: return QStringLiteral("ic_turn_left.svg");
  case LaneWay::MergeToLeft:
  case LaneWay::SlightLeft: return QStringLiteral("ic_turn_left_slight.svg");
  case LaneWay::SlightRight:
  case LaneWay::MergeToRight: return QStringLiteral("ic_turn_right_slight.svg");
  case LaneWay::Right: return QStringLiteral("ic_turn_right.svg");
  case LaneWay::SharpRight: return QStringLiteral("ic_turn_right_sharp.svg");
  case LaneWay::ReverseRight: return QStringLiteral("ic_turn_uright.svg");
  default: return QStringLiteral("ic_turn_straight.svg");
  }
}

// Colors from the map styles, as {color, textColor}.
std::pair<QString, QString> ShieldColors(ftypes::RoadShieldType type)
{
  using ftypes::RoadShieldType;
  QString color = QStringLiteral("#ffffff");
  QString textColor = QStringLiteral("#000000");
  switch (type)
  {
  case RoadShieldType::Generic_Green:
    color = "#309302";
    textColor = "#ffffff";
    break;
  case RoadShieldType::Generic_Blue:
    color = "#1a5ec1";
    textColor = "#ffffff";
    break;
  case RoadShieldType::Generic_Red:
    color = "#e63534";
    textColor = "#ffffff";
    break;
  case RoadShieldType::Generic_Orange: color = "#ffbe00"; break;
  case RoadShieldType::US_Interstate:
    color = "#1a5ec1";
    textColor = "#ffffff";
    break;
  case RoadShieldType::UK_Highway:
    color = "#309302";
    textColor = "#ffd400";
    break;
  default: break;
  }
  return {color, textColor};
}

void AppendShields(QVariantList & parts, ftypes::RoadShieldsSetT const & shields)
{
  for (auto const & shield : shields)
  {
    if (shield.m_type == ftypes::RoadShieldType::Hidden)
      continue;
    auto const [color, textColor] = ShieldColors(shield.m_type);
    parts.append(QVariantMap{
        {"shield", true}, {"text", QString::fromStdString(shield.m_name)}, {"color", color}, {"textColor", textColor}});
  }
}

void AppendExits(QVariantList & parts, ftypes::RoadShieldsSetT const & exits)
{
  for (auto const & exit : exits)
    if (exit.m_type != ftypes::RoadShieldType::Hidden)
      parts.append(QVariantMap{{"exit", true}, {"text", QString::fromStdString(exit.m_name)}});
}

void AppendText(QVariantList & parts, std::string const & text)
{
  if (!text.empty())
    parts.append(QVariantMap{{"text", QString::fromStdString(text)}});
}

// Splits the next street into {text}, {exit, text} and {shield, text, color, textColor} parts, like
// RoadShieldUtils.composeInstruction() of CoMaps Android: exit numbers and shields from the structured fields
// of the road, else the preformatted street name.
QVariantList StreetParts(routing::FollowingInfo const & info)
{
  auto const & shields = info.m_nextStreetShields;
  QVariantList parts;
  bool const hasExitInfo =
      !info.m_nextJunctionRef.empty() || !info.m_nextDestinationRef.empty() || !info.m_nextDestination.empty();
  if (info.m_nextIsLink || hasExitInfo)
  {
    if (!info.m_nextJunctionRef.empty())
    {
      if (!shields.m_junctionRoadShields.empty())
        AppendExits(parts, shields.m_junctionRoadShields);
      else
        AppendText(parts, info.m_nextJunctionRef);
    }
    if (!info.m_nextDestinationRef.empty())
    {
      if (!shields.m_targetRoadShields.empty())
        AppendShields(parts, shields.m_targetRoadShields);
      else
        AppendText(parts, info.m_nextDestinationRef);
    }
    if (!info.m_nextDestination.empty())
    {
      // "A; B" as "A / B".
      auto destination = QString::fromStdString(info.m_nextDestination).split(';');
      for (auto & place : destination)
        place = place.trimmed();
      parts.append(QVariantMap{{"text", destination.join(QStringLiteral(" / "))}});
    }
    else
    {
      AppendText(parts, info.m_nextName);
    }
  }
  else
  {
    if (!info.m_nextRef.empty())
      AppendShields(parts, shields.m_targetRoadShields);
    AppendText(parts, info.m_nextName);
  }

  if (parts.isEmpty())
    AppendText(parts, info.m_nextStreetName);
  return parts;
}

// An active lane shows its recommended way, others their first way.
QVariantList Lanes(routing::turns::lanes::LanesInfo const & lanes)
{
  using routing::turns::lanes::LaneWay;
  QVariantList result;
  for (auto const & lane : lanes)
  {
    bool const active = lane.recommendedWay != LaneWay::None;
    LaneWay way = lane.recommendedWay;
    for (uint8_t i = 0; !active && i < static_cast<uint8_t>(LaneWay::Count); ++i)
    {
      if (lane.laneWays.Contains(static_cast<LaneWay>(i)))
      {
        way = static_cast<LaneWay>(i);
        break;
      }
    }
    result.append(QVariantMap{{"icon", LaneIcon(way)}, {"active", active}});
  }
  return result;
}

QVariantMap TransitStepItem(TransitStepInfo const & step)
{
  bool const walk = step.m_type == TransitType::Pedestrian || step.m_type == TransitType::IntermediatePoint;
  QVariantMap item;
  item["icon"] = TransitIcon(step.m_type);
  item["number"] = QString::fromStdString(step.m_number);
  if (!walk)
  {
    auto const color = QColor::fromRgba(step.m_colorARGB);
    item["color"] = color.name();
    // Readable on light line colors too.
    item["textColor"] = qGray(color.rgb()) > 150 ? QStringLiteral("#000000") : QStringLiteral("#ffffff");
  }
  return item;
}

// Distances between the points of a ruler route with stops, the stops in between, like
// RoutingBottomMenuController.pointsToRulerSteps() on Android.
// The vehicle whose routing options apply to a Routing::RouterType; the ruler has none.
std::optional<routing::VehicleType> OptionsVehicle(int routerType)
{
  switch (routerType)
  {
  case Routing::Vehicle: return routing::VehicleType::Car;
  case Routing::Pedestrian: return routing::VehicleType::Pedestrian;
  case Routing::Bicycle: return routing::VehicleType::Bicycle;
  // The core gives transit the walking options.
  case Routing::Transit: return routing::VehicleType::Transit;
  default: return {};
  }
}

QVariantList RulerSteps(std::vector<RouteMarkData> const & points)
{
  QVariantList steps;
  if (points.size() <= 2)
    return steps;
  for (size_t i = 1; i < points.size(); ++i)
  {
    if (i > 1)
    {
      auto const stop = QStringLiteral("route_point_%1.svg").arg(std::min<size_t>(i - 1, 9), 2, 10, QChar('0'));
      steps.append(QVariantMap{{"icon", stop}});
    }
    auto const distance =
        platform::Distance::CreateFormatted(mercator::DistanceOnEarth(points[i - 1].m_position, points[i].m_position));
    steps.append(QVariantMap{{"number", QString::fromStdString(distance.ToString())}});
  }
  return steps;
}
}  // namespace

Routing::Routing(Framework & framework, std::function<QVariantMap()> routeOrigin,
                 std::function<bool()> guidancePositionReady, QObject * parent)
  : QObject(parent)
  , m_framework(framework)
  , m_routeOrigin(std::move(routeOrigin))
  , m_guidancePositionReady(std::move(guidancePositionReady))
  , m_voice(new VoiceGuide(this))
  , m_neuralVoice(new NeuralVoice(this))
  , m_voicePacks(new VoicePacks(this))
{
  connect(m_voicePacks, &VoicePacks::changed, this, &Routing::voicePackTransferChanged);
  connect(m_voicePacks, &VoicePacks::catalogueChanged, this, &Routing::voicePacksChanged);
  connect(m_voicePacks, &VoicePacks::installed, this, [this](QString const &)
  {
    m_neuralVoice->Reset();
    UpdateVoiceLocale();
  });
  SetupVoice();
  // The framework saves the vehicle style, which stays after the app is closed while navigating.
  UpdateNavigationStyle();
  SetupRouteBuildingListener();
  m_alternativeWatchdog.setSingleShot(true);
  connect(&m_alternativeWatchdog, &QTimer::timeout, this, [this]()
  {
    if (!m_building || (m_alternativePhase!=AlternativePhase::Collecting && m_alternativePhase!=AlternativePhase::Selecting)) return;
    ++m_resultGeneration;
    m_framework.GetRoutingManager().CloseRouting(false);
    OnRouteBuilt(static_cast<int>(RouterResultCode::Cancelled), {});
  });
  SubscribeToMapDownloads();

  // A restored route starts at the position once it is found.
  m_framework.GetRoutingManager().SetRouteRecommendationListener([this](RoutingManager::Recommendation r)
  {
    if (r == RoutingManager::Recommendation::RebuildAfterPointsLoading && !m_navigating)
    {
      if (ResumeDrivingAtPosition() || m_resumeDriving)
        return;
      auto const points = m_framework.GetRoutingManager().GetRoutePoints();
      if (!points.empty() && points.front().m_isMyPosition) setStartToMyPosition();
      else if (points.size() >= 2) Build();
    }
  });

  StartDarkOutsideTimer();

  connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state)
  {
    if (state != Qt::ApplicationActive)
      SaveRouteForRestart();
  });
}

void Routing::SetupRouteBuildingListener()
{
  m_framework.GetRoutingManager().SetRouteBuildingListener(
      [this](RouterResultCode code, storage::CountriesSet const & absent)
  {
    // BuildRoute() reports Cancelled synchronously, on this thread; a superseded build reports nothing.
    if (code == RouterResultCode::Cancelled)
    {
      m_buildCancelled = true;
      return;
    }
    QStringList ids;
    for (auto const & id : absent)
      ids.append(QString::fromStdString(id));
    // Queued: the result can arrive inside BuildRoute(), which OnRouteBuilt() may call again.
    QTimer::singleShot(0, this, [this, code = static_cast<int>(code), ids, generation = m_resultGeneration]
    {
      if (generation == m_resultGeneration)
        OnRouteBuilt(code, ids);
    });
  });
}

// Rebuild once the missing maps are downloaded.
void Routing::SubscribeToMapDownloads()
{
  m_storageSlot = m_framework.GetStorage().Subscribe(
      [this](storage::CountryId const & id)
  {
    if (!m_missingMaps.contains(QString::fromStdString(id)))
      return;
    emit missingMapsProgressChanged();
    // A rebuild would close the route being followed.
    if (m_navigating)
      return;
    auto & storage = m_framework.GetStorage();
    for (auto const & missing : m_missingMaps)
      if (MapAttrs(storage, missing.toStdString()).m_status != storage::NodeStatus::OnDisk)
        return;
    Build();
  }, [this](storage::CountryId const & id, downloader::Progress const &)
  {
    if (m_missingMaps.contains(QString::fromStdString(id)))
      emit missingMapsProgressChanged();
  });
}

// Sunset and sunrise also matter outside navigation, for the scheduled appearance.
void Routing::StartDarkOutsideTimer()
{
  m_darkOutsideTimer.setInterval(kDarkOutsideCheckIntervalMs);
  connect(&m_darkOutsideTimer, &QTimer::timeout, this, [this]
  {
    m_darkOutsideCheckMs = 0;
    UpdateDarkOutside();
  });
  m_darkOutsideTimer.start();
  UpdateDarkOutside();
}

Routing::~Routing()
{
  StopGuidance();
  SaveRouteForRestart();
  RoutingOptions::ClearTemporaryOptions();
  m_framework.GetStorage().Unsubscribe(m_storageSlot);
  // RoutingManager requires a listener.
  m_framework.GetRoutingManager().SetRouteBuildingListener([](RouterResultCode, storage::CountriesSet const &) {});
  m_framework.GetRoutingManager().SetRouteRecommendationListener(nullptr);
}

bool Routing::active() const
{
  return m_framework.GetRoutingManager().GetRoutePointsCount() > 0;
}

int Routing::routerType() const
{
  return static_cast<int>(routing::GetLastUsedRouter());
}

void Routing::setRouterType(int type)
{
  if (type < Vehicle || type > Ruler || (modeSelected() && type == routerType()))
    return;
  SetWaitingToStart(false);
  SetDrivingRecoveryPending(false);
  UseRouter(type);
  if (EnsureDefaultStart())
    emit pointsChanged();
  Build();
}

void Routing::UseRouter(int type)
{
  if (type!=routerType())
  {
    ResetAlternatives();
    m_journeyOptionsType=-1;
    m_journeyOptimize.reset();
    emit optionsChanged();
  }
  auto & manager = m_framework.GetRoutingManager();
  auto const router = static_cast<routing::RouterType>(type);
  manager.SetRouter(router);
  manager.SetLastUsedRouter(router);
  m_modeSelected = true;
  emit routerTypeChanged();
}

QVariantList Routing::points() const
{
  QVariantList points;
  for (auto const & point : m_framework.GetRoutingManager().GetRoutePoints())
  {
    QVariantMap item;
    item["type"] = static_cast<int>(point.m_pointType);
    item["isMyPosition"] = point.m_isMyPosition;
    QString title = QString::fromStdString(point.m_title);
    if (point.m_isMyPosition)
    {
      title = Localized("core_my_position");
    }
    else if (title.isEmpty())
    {
      // E.g. "My position" restored after a restart, which the core saves as a point without a name.
      auto const latLon = mercator::ToLatLon(point.m_position);
      title = FormatLatLon(latLon.m_lat, latLon.m_lon);
    }
    item["title"] = title;
    item["subtitle"] = QString::fromStdString(point.m_subTitle);
    item["x"] = point.m_position.x;
    item["y"] = point.m_position.y;
    points.append(item);
  }
  return points;
}

std::optional<m2::PointD> Routing::CurrentRouteOrigin() const
{
  // The renderer updates its marker asynchronously. Prefer the actual
  // observation and never resurrect a marker after expiry or revocation.
  auto const fix = m_routeOrigin();
  if (!fix.isEmpty())
    return mercator::FromLatLon(fix.value("lat").toDouble(), fix.value("lon").toDouble());
  return m_guidancePositionReady() ? m_framework.GetCurrentPosition() : std::nullopt;
}

QVariantList Routing::transitEndpoints() const
{
  auto const points = m_framework.GetRoutingManager().GetRoutePoints();
  if (points.size() != 2 || points.front().m_pointType != RouteMarkType::Start ||
      points.back().m_pointType != RouteMarkType::Finish)
    return {};
  QVariantList result;
  for (auto const & point : points)
  {
    auto position = point.m_position;
    if (point.m_isMyPosition)
    {
      auto const current = CurrentRouteOrigin();
      if (!current)
        return {};
      position = *current;
    }
    auto const ll = mercator::ToLatLon(position);
    result.append(QVariantMap{{"lat", ll.m_lat}, {"lon", ll.m_lon},
                             {"myPosition", point.m_isMyPosition},
                             {"name", point.m_isMyPosition ? Localized("core_my_position")
                                                           : QString::fromStdString(point.m_title)}});
  }
  return result;
}

bool Routing::startTransitWalk(double lat, double lon, QString const & name)
{
  auto const current = CurrentRouteOrigin();
  if (!current || !HasStreetPosition() || !std::isfinite(lat) || !std::isfinite(lon) || std::abs(lat) > 85 || std::abs(lon) > 180)
    return false;
  if (m_navigating)
    stopNavigation();
  auto & manager = m_framework.GetRoutingManager();
  manager.CloseRouting(true /* removeRoutePoints */);
  UseRouter(Pedestrian);
  RouteMarkData start;
  start.m_pointType = RouteMarkType::Start;
  start.m_isMyPosition = true;
  start.m_position = *current;
  RouteMarkData finish;
  finish.m_pointType = RouteMarkType::Finish;
  finish.m_title = name.toStdString();
  finish.m_position = mercator::FromLatLon(lat, lon);
  manager.AddRoutePoint(std::move(start), false);
  manager.AddRoutePoint(std::move(finish), false);
  m_framework.DeactivateMapSelection();
  m_startWhenBuilt = true;
  OnPointsChanged();
  return true;
}

QString Routing::voiceText(QString const & key, QStringList const & args) const
{
  if (!voiceAvailable()) return {};
  QString result = QString::fromStdString(platform::GetVoiceLocalizedString(voiceLanguage().toStdString(), key.toStdString()));
  for (int i = 0; i < args.size(); ++i) result.replace(QStringLiteral("%") + QString::number(i+1) + QStringLiteral("$@"), args[i]);
  if (!args.isEmpty()) result.replace(QStringLiteral("%@"), args[0]);
  return result;
}

void Routing::speakTransit(QString const & text)
{
  if (!text.isEmpty())
  {
    m_lastGuidance = QStringList{text.left(300)};
    if (voiceEnabled()) SpeakGuidance(m_lastGuidance);
  }
}

QString Routing::missingMapsSize() const
{
  qint64 size = 0;
  for (auto const & id : m_missingMaps)
    size += static_cast<qint64>(MapAttrs(m_framework.GetStorage(), id.toStdString()).m_mwmSize);
  return FormatSize(size);
}

bool Routing::downloadingMissingMaps() const
{
  using storage::NodeStatus;
  return std::any_of(m_missingMaps.begin(), m_missingMaps.end(), [this](QString const & id)
  {
    auto const status = MapAttrs(m_framework.GetStorage(), id.toStdString()).m_status;
    return status == NodeStatus::Downloading || status == NodeStatus::InQueue || status == NodeStatus::Applying;
  });
}

double Routing::missingMapsProgress() const
{
  storage::CountriesVec ids;
  for (auto const & id : m_missingMaps)
    ids.push_back(id.toStdString());
  auto const progress = m_framework.GetStorage().GetOverallProgress(ids);
  return progress.m_bytesTotal > 0 ? static_cast<double>(progress.m_bytesDownloaded) / progress.m_bytesTotal : 0;
}

int Routing::journeyAvoidRoads() const
{
  return m_journeyOptionsType==routerType()?m_journeyOptionsMask:avoidRoads();
}

bool Routing::journeyOptimization() const
{
  return m_journeyOptimize.value_or(routeOptimization());
}

void Routing::applyJourneyOptions(int mask, bool optimize)
{
  auto const vehicle=OptionsVehicle(routerType());
  if (!vehicle || !active() || m_navigating) return;
  int const permitted=routerType()==Vehicle?RoutingOptions::kVehicleOptionsMask:RoutingOptions::kPedestrianOptionsMask;
  mask &= permitted;
  if ((mask&Dirty) && (mask&Paved)) mask &= ~Paved;
  int const previous=journeyAvoidRoads();
  bool const wasOptimized=journeyOptimization();
  m_journeyOptionsType=routerType();
  m_journeyOptionsMask=mask;
  m_journeyOptimize=optimize;
  emit optionsChanged();
  if (optimize && !wasOptimized && ReorderWaypoints(false)) OnPointsChanged();
  else if (previous!=mask) Build();
}

int Routing::avoidRoads() const
{
  return avoidedRoads(routerType());
}

int Routing::avoidedRoads(int routerType) const
{
  auto const vehicle = OptionsVehicle(routerType);
  if (!vehicle)
    return 0;
  return RoutingOptions::LoadPersistentOptions(*vehicle).GetOptions();
}

void Routing::setRoadAvoided(int routerType, int road, bool avoid)
{
  auto const vehicle = OptionsVehicle(routerType);
  if (!vehicle)
    return;
  auto options = RoutingOptions::LoadPersistentOptions(*vehicle);
  if (avoid)
    options.Add(static_cast<RoutingOptions::Option>(road));
  else
    options.Remove(static_cast<RoutingOptions::Option>(road));
  RoutingOptions::SaveOptionsToSettings(options);
  emit optionsChanged();
}

bool Routing::canStart() const
{
  auto const type = routerType();
  return m_built && !m_building && type != Ruler && type != Transit;
}

bool Routing::startIsMyPosition() const
{
  auto const points = m_framework.GetRoutingManager().GetRoutePoints();
  return !points.empty() && points.front().m_isMyPosition;
}

bool Routing::disclaimerAccepted() const
{
  return LoadSetting(kDisclaimerSetting, false);
}

void Routing::acceptDisclaimer()
{
  settings::Set(kDisclaimerSetting, true);
  emit disclaimerChanged();
}

bool Routing::canAddStop() const
{
  // The start and the finish, and the stops between them.
  size_t const maxPoints = RoutePointsLayout::kMaxIntermediatePointsCount + 2;
  return m_framework.GetRoutingManager().GetRoutePointsCount() < maxPoints;
}

void Routing::SaveRouteForRestart()
{
  // Startup can change the application state before the saved route has been loaded.
  if (!active())
    return;

  auto & manager = m_framework.GetRoutingManager();
  bool const resumeDrive = routerType() == Vehicle && !manager.IsRouteFinished() &&
                           manager.GetRoutePointsCount() >= 2 &&
                           (m_navigating || m_resumeDriving || m_startWhenBuilt);
  m_drivingSavedAt = resumeDrive ? QDateTime::currentMSecsSinceEpoch() : 0;
  settings::Set(kDrivingRecoveryTime, static_cast<int64_t>(m_drivingSavedAt / 1000));
  if (resumeDrive || m_navigating || m_built)
    manager.SaveRoutePoints();
  else
    // A restart must not bring back an earlier route of this planning.
    manager.DeleteSavedRoutePoints();
}

void Routing::restoreSavedRoute()
{
  auto & manager = m_framework.GetRoutingManager();
  if (active() || !manager.HasSavedRoutePoints())
    return;
  m_useDefaultStart = false;
  auto const saved = LoadSetting(kDrivingRecoveryTime, int64_t{0});
  auto const now = QDateTime::currentMSecsSinceEpoch() / 1000;
  bool const recentDrive = routerType() == Vehicle && disclaimerAccepted() && saved > 0 && saved <= now &&
                           now - saved <= kDrivingRecoveryWindowSeconds;
  manager.LoadRoutePoints([self = QPointer<Routing>(this), recentDrive, saved](bool success)
  {
    if (!success || !self)
      return;
    // Saved routes already carry the selection from their original planning session.
    self->m_modeSelected = true;
    emit self->routerTypeChanged();
    if (recentDrive && self->routerType() == Vehicle && self->m_framework.GetRoutingManager().GetRoutePointsCount() >= 2)
    {
      self->m_drivingRecoveryDeadline = saved + kDrivingRecoveryWindowSeconds;
      self->SetDrivingRecoveryPending(true);
      if (!self->ResumeDrivingAtPosition())
        emit self->pointsChanged();
      return;
    }
    self->OnPointsChanged();
  });
}

void Routing::SetDrivingRecoveryPending(bool pending)
{
  if (std::exchange(m_resumeDriving, pending) != pending)
    emit drivingRecoveryChanged();
}

bool Routing::ResumeDrivingAtPosition()
{
  if (!m_resumeDriving || !HasJourneyOrigin())
    return false;
  SetDrivingRecoveryPending(false);
  if (QDateTime::currentMSecsSinceEpoch() / 1000 > m_drivingRecoveryDeadline)
  {
    OnPointsChanged();
    return true;
  }
  m_startWhenBuilt = true;
  LOG(LINFO, ("Restoring active driving guidance"));
  setStartToMyPosition();
  return true;
}

void Routing::SetWaitingToStart(bool waiting)
{
  if (std::exchange(m_waitingToStart, waiting) != waiting)
    emit waitingToStartChanged();
}

bool Routing::HasJourneyOrigin() const
{
  if (m_guidancePositionReady())
    return CurrentRouteOrigin().has_value();
  auto const origin = m_routeOrigin();
  return positioning::CanStartFromEstimate(origin.value("received").toDouble(),
                                            origin.value("accuracy").toDouble(),
                                            QDateTime::currentMSecsSinceEpoch());
}

bool Routing::HasStreetPosition() const
{
  if (!m_guidancePositionReady())
    return false;
  auto const fix = m_routeOrigin();
  // Simulated navigation uses the engine position without a device observation.
  return fix.isEmpty() ? m_framework.GetCurrentPosition().has_value()
                       : positioning::Measured(fix.value("accuracy").toDouble(), positioning::kGuidanceAccuracyM);
}

void Routing::start()
{
  if (m_navigating || !canStart())
    return;
  if (!HasJourneyOrigin())
  {
    SetWaitingToStart(true);
    return;
  }
  SetWaitingToStart(false);
  if (m_needsBetterOrigin || (m_builtFromArea && HasStreetPosition()))
  {
    m_startWhenBuilt = true;
    Build();
    return;
  }
  auto & manager = m_framework.GetRoutingManager();
  // Navigation needs the route to start at the position; a finish at the position swaps with the start.
  auto points = manager.GetRoutePoints();
  if (!points.empty() && !points.front().m_isMyPosition)
  {
    m_startWhenBuilt = true;
    if (points.back().m_isMyPosition && points.back().m_pointType == RouteMarkType::Finish)
    {
      auto start = points.front();
      auto finish = points.back();
      start.m_pointType = RouteMarkType::Finish;
      finish.m_pointType = RouteMarkType::Start;
      manager.AddRoutePoint(std::move(finish), false /* optimize */);
      manager.AddRoutePoint(std::move(start), false /* optimize */);
      OnPointsChanged();
    }
    else
    {
      setStartToMyPosition();
    }
    return;
  }
  ClearElevationActivePoint();
  cancelPick();
  m_startedFromArea = !HasStreetPosition();
  // The trip and overview are usable immediately. Keep the matching engine
  // in planning mode until a precise fix can anchor the route.
  if (!m_startedFromArea)
    manager.FollowRoute();
  m_navigating = true;
  m_savedNextStop = -1;
  SaveRouteForRestart();
  m_darkOutsideCheckMs = 0;
  m_neuralVoice->Reset();
  UpdateVoiceLocale();
  UpdateNavigationStyle();
  emit navigatingChanged();
  emit navigationChanged();
  UpdateNavigation(-1.0);
}

void Routing::close()
{
  StopGuidance();
  EndNavigation();
}

void Routing::EndNavigation()
{
  // First, so that the route panel doesn't show the closing route.
  CloseRoute();
  if (m_navigating)
    LeaveNavigation();
}

void Routing::LeaveNavigation()
{
  m_navigating = false;
  m_aligning = false;
  m_areaTracker = {};
  m_startedFromArea = false;
  settings::Set(kDrivingRecoveryTime, int64_t{0});
  m_navigation.clear();
  m_nextDrivingStep = -1;
  UpdateVoiceLocale();
  UpdateNavigationStyle();
  emit navigatingChanged();
  emit navigationChanged();
}

std::string Routing::AppVoiceLanguage() const
{
  std::string selected;
  (void)settings::Get("AtlasFishInterfaceLanguage", selected);
  auto code = cmf_locale::Resolve(selected, languages::GetCurrentOrig(), languages::GetCurrentTwine());
  if (code == "zh-HK") code = "yue";
  if (code == "zh-Hant") code = "zh-Hans";
  return code;
}

bool Routing::preferNaturalVoice() const
{
  return LoadSetting("SailNavNaturalVoice", true);
}

bool Routing::naturalVoice() const
{
  return SelectVoice(m_navigating).neural;
}

Routing::VoiceSelection Routing::SelectVoice(bool road) const
{
  auto const preferred = wantedVoiceLanguage();
  auto const roadLocale = [road](QString const & code)
  {
    return !road || !VoiceLanguageName(code.toStdString()).isEmpty();
  };
  auto const canUseNeural = [this, road, &roadLocale](QString const & code)
  {
    return roadLocale(code) && (!road || m_voicePacks->Road(code)) &&
           m_neuralVoice->Available(code) && m_voicePacks->Available(code);
  };
  bool const preferredNeural = canUseNeural(preferred);
  if (preferNaturalVoice() && preferredNeural)
    return {preferred, true};
  if (roadLocale(preferred) && m_voice->IsAvailable() && m_voice->Language() == preferred.toStdString())
    return {preferred, false};
  if (preferredNeural)
    return {preferred, true};

  auto const english = QStringLiteral("en");
  if (preferred != english && canUseNeural(english))
    return {english, true};
  return {};
}

void Routing::UpdateVoiceLocale()
{
  auto & manager = m_framework.GetRoutingManager();
  auto const roadVoice = SelectVoice(true);
  // Recalculation notifications consult the text locale even when audio is disabled.
  auto const locale = roadVoice.language.isEmpty() ? std::string("en") : roadVoice.language.toStdString();
  if (manager.GetTurnNotificationsLocale() != locale)
  {
    m_lastGuidance.clear();
    manager.SetTurnNotificationsLocale(locale);
  }
  manager.EnableTurnNotifications(m_navigating && !m_startedFromArea && LoadSetting(kVoiceEnabledSetting, true) &&
                                  !roadVoice.language.isEmpty());
  emit voiceChanged();
}

void Routing::setPreferNaturalVoice(bool enabled)
{
  StopGuidance();
  settings::Set("SailNavNaturalVoice", enabled);
  if (enabled) m_neuralVoice->Reset();
  UpdateVoiceLocale();
}

void Routing::StopGuidance()
{
  m_neuralVoice->Stop();
  m_voice->Stop();
}

void Routing::cancelGuidance() { StopGuidance(); m_lastGuidance.clear(); }

void Routing::SpeakGuidance(QStringList const & texts)
{
  if (texts.isEmpty()) return;
  auto const voice = SelectVoice(m_navigating);
  if (voice.language.isEmpty())
    return;
  if (voice.neural)
  {
    m_voice->Stop();
    auto const failed = [this, texts, code = voice.language]
    {
      LOG(LWARNING, ("Navigation voice playback failed"));
      UpdateVoiceLocale();
      if (voiceEnabled() && QString::fromStdString(m_voice->Language()) == code) m_voice->Speak(texts);
    };
    if (!m_neuralVoice->Speak(texts, voiceVolume(), voice.language, m_voicePacks->Args(voice.language), failed))
      failed();
    return;
  }
  m_voice->Speak(texts);
}

void Routing::SetupVoice()
{
  auto const saved = LoadSetting(kVoiceLanguageSetting, std::string());
  auto const canonical = cmf_locale::CanonicalChoice(saved);
  if (canonical != saved) settings::Set(kVoiceLanguageSetting, canonical);
  connect(m_voice, &VoiceGuide::changed, this, [this]
  {
    if (m_voice->IsAvailable())
      m_voice->SetSpeechNoteVoice(
          QString::fromStdString(LoadSetting(VoiceSetting(m_voice->Language()), std::string())));
    UpdateVoiceLocale();
  });
  m_voice->SetPreferredLanguage(WantedVoiceLanguage(), AppVoiceLanguage());
  m_voice->SetVolume(voiceVolume());
  // Discover local voices once; the voice page and navigation start refresh availability.
  if (LoadSetting(kVoiceEnabledSetting, true)) m_voice->Refresh();
  else m_voice->FindPrograms();
  UpdateVoiceLocale();
}

bool Routing::voiceAvailable() const
{
  return !SelectVoice(m_navigating).language.isEmpty();
}

bool Routing::voiceEnabled() const
{
  return LoadSetting(kVoiceEnabledSetting, true) && voiceAvailable();
}

void Routing::setVoiceEnabled(bool enabled)
{
  settings::Set(kVoiceEnabledSetting, enabled);
  if (!enabled)
    StopGuidance();
  else
    m_neuralVoice->Reset();
  UpdateVoiceLocale();
  if (enabled && m_navigating && m_navigation.value("planned").toBool())
    repeatGuidance();
}

QString Routing::voiceLanguage() const
{
  return SelectVoice(m_navigating).language;
}

void Routing::setVoiceLanguage(QString const & language)
{
  auto code = cmf_locale::CanonicalChoice(language.toStdString());
  if (code == "zh-HK") code = "yue";
  if (code == "zh-Hant") code = "zh-Hans";
  if (!code.empty() && m_voicePacks->Row(QString::fromStdString(code)).isEmpty() && VoiceLanguageName(code).isEmpty()) return;
  settings::Set(kVoiceLanguageSetting, code);
  StopGuidance(); m_lastGuidance.clear(); m_neuralVoice->Reset();
  m_voice->SetPreferredLanguage(code, AppVoiceLanguage());
  UpdateVoiceLocale();
}
QString Routing::voiceLanguageName() const
{
  auto name = m_voicePacks->Name(voiceLanguage());
  return name.isEmpty() ? VoiceLanguageName(voiceLanguage().toStdString()) : name;
}
int Routing::voiceLanguageIndex() const
{
  auto const languages = voiceLanguages();
  auto const saved = followVoiceLanguage() ? QString() : wantedVoiceLanguage();
  for (int i = 0; i < languages.size(); ++i)
    if (languages.at(i).toMap().value("code").toString() == saved) return i;
  return 0;
}
QVariantList Routing::voiceLanguages() const
{
  QVariantList languages{QVariantMap{{"code",QString()},{"name",Localized("auto")},{"speechNote",false}}};
  QSet<QString> seen;
  for (auto const & value:m_voicePacks->Rows())
  {
    auto r=value.toMap(); auto code=r.value("code").toString();
    if (!r.value("installed").toBool() && code != wantedVoiceLanguage()) continue;
    seen.insert(code);
    languages.append(QVariantMap{{"code",code},{"name",r.value("name")},{"speechNote",false}});
  }
  for (auto const & code:m_voice->Languages())
  {
    auto q=QString::fromStdString(code); if (seen.contains(q) || cmf_locale::CanonicalChoice(code) != code) continue;
    languages.append(QVariantMap{{"code",q},{"name",VoiceLanguageName(code)},{"speechNote",m_voice->HasSpeechNoteVoice(code)}});
  }
  return languages;
}
QString Routing::wantedVoiceLanguage() const { return QString::fromStdString(WantedVoiceLanguage()); }
bool Routing::followVoiceLanguage() const { return LoadSetting(kVoiceLanguageSetting, std::string()).empty(); }
QString Routing::selectedVoiceName() const
{
  if (naturalVoice()) return m_voicePacks->Row(voiceLanguage()).value("voice").toString();
  return voiceLanguageName();
}
bool Routing::roadVoiceAvailable() const
{
  return !SelectVoice(true).language.isEmpty();
}
QVariantList Routing::voicePacks() const
{
  auto rows=m_voicePacks->Rows();
  for (auto & v:rows) {auto r=v.toMap();r.insert("road",r.value("road").toBool() && !VoiceLanguageName(r.value("code").toString().toStdString()).isEmpty());v=r;}
  return rows;
}
bool Routing::voicePackBusy() const{return m_voicePacks->Busy();}
QString Routing::voicePackActive() const{return m_voicePacks->ActiveCode();}
double Routing::voicePackProgress() const{return m_voicePacks->Progress();}
QString Routing::voicePackStatus() const{return m_voicePacks->Status();}
QString Routing::voicePackError() const{return m_voicePacks->Error();}
void Routing::installVoicePack(QString const & code,bool approveMissingDigest){m_voicePacks->Install(code,approveMissingDigest);}
void Routing::cancelVoicePack(){m_voicePacks->Cancel();}
void Routing::removeVoicePack(QString const & code){StopGuidance();m_voicePacks->Remove(code);m_neuralVoice->Reset();m_lastGuidance.clear();UpdateVoiceLocale();}
void Routing::useVoicePack(QString const & code){if(!m_voicePacks->Available(code))return;settings::Set("SailNavNaturalVoice",true);setVoiceLanguage(code);}
void Routing::previewVoicePack(QString const & code)
{
  if(!m_voicePacks->Available(code))return;
  StopGuidance();m_neuralVoice->Reset();
  m_neuralVoice->Speak(QStringList{m_voicePacks->Sample(code)},voiceVolume(),code,m_voicePacks->Args(code),[this]{UpdateVoiceLocale();});
}
QString Routing::voicePackNotices(QString const & code) const{return m_voicePacks->Notices(code);}

bool Routing::speechNoteInstalled() const
{
  return m_voice->IsSpeechNoteInstalled();
}

std::string Routing::WantedVoiceLanguage() const
{
  auto const preferred = LoadSetting(kVoiceLanguageSetting, std::string());
  auto code=preferred.empty() ? AppVoiceLanguage() : cmf_locale::CanonicalChoice(preferred);
  if(code=="zh-Hant")code="zh-Hans";
  if(code=="zh-HK")code="yue";
  return code;
}

QString Routing::wantedVoiceLanguageName() const
{
  auto name=m_voicePacks->Name(wantedVoiceLanguage());
  return name.isEmpty()?VoiceLanguageName(WantedVoiceLanguage()):name;
}

bool Routing::wantedHasSpeechNoteVoice() const
{
  return m_voice->HasSpeechNoteVoice(WantedVoiceLanguage());
}

bool Routing::announceStreets() const
{
  return LoadSetting(kAnnounceStreetsSetting, false);
}

void Routing::setAnnounceStreets(bool announce)
{
  settings::Set(kAnnounceStreetsSetting, announce);
  emit voiceChanged();
}

int Routing::voiceVolume() const
{
  return qRound(std::clamp(LoadSetting(kVoiceVolumeSetting, 1.0), 0.0, 1.0) * 100);
}

void Routing::setVoiceVolume(int volume)
{
  if (volume == voiceVolume())
    return;
  settings::Set(kVoiceVolumeSetting, volume / 100.0);
  m_voice->SetVolume(volume);
  emit voiceChanged();
}

QVariantList Routing::voices() const
{
  auto const voices = m_voice->SpeechNoteVoices();
  if (voices.empty())
    return {};
  QVariantList result{QVariantMap{{"id", QString()}, {"name", Localized("auto")}}};
  for (auto const & [id, name] : voices)
    result.append(QVariantMap{{"id", id}, {"name", name}});
  return result;
}

QString Routing::voice() const
{
  return QString::fromStdString(LoadSetting(VoiceSetting(m_voice->Language()), std::string()));
}

void Routing::setVoice(QString const & voice)
{
  settings::Set(VoiceSetting(m_voice->Language()), voice.toStdString());
  m_voice->SetSpeechNoteVoice(voice);
  emit voiceChanged();
}

void Routing::refreshVoice()
{
  m_neuralVoice->Reset();
  m_voice->Refresh();
  UpdateVoiceLocale();
}

void Routing::openSpeechNote()
{
  m_voice->OpenSpeechNote();
}

void Routing::testVoice()
{
  if (naturalVoice()) { previewVoicePack(voiceLanguage()); return; }
  // Turn instructions rather than app texts, which are in the app language that may have no voice.
  std::pair<char const *, char const *> constexpr kTests[] = {{"in_200_meters", "make_a_left_turn"},
                                                              {"in_1_kilometer", "make_a_slight_right_turn"},
                                                              {nullptr, "you_have_reached_the_destination"}};
  if (!voiceAvailable())
    return;
  auto const text = platform::GetTextByIdFactory(platform::TextSource::TtsSound, voiceLanguage().toStdString());
  if (!text)
    return;
  auto const & [distance, turn] = kTests[m_voiceTestIndex];
  QStringList speech;
  if (distance)
    speech.append(QString::fromStdString((*text)(distance)));
  speech.append(QString::fromStdString((*text)(turn)));
  SpeakGuidance(speech);
  m_voiceTestIndex = (m_voiceTestIndex + 1) % std::size(kTests);
}

void Routing::UpdateNavigationStyle()
{
  m_framework.SwitchToUsingVehicleStyle(m_navigating && routerType() == Vehicle);
}

void Routing::UpdateDarkOutside()
{
  auto const nowMs = QDateTime::currentMSecsSinceEpoch();
  if (m_darkOutsideCheckMs != 0 && nowMs - m_darkOutsideCheckMs < kDarkOutsideCheckIntervalMs)
    return;
  m_darkOutsideCheckMs = nowMs;
  bool dark = false;
  if (auto const position = m_framework.GetCurrentPosition())
  {
    auto const latLon = mercator::ToLatLon(*position);
    auto const dayTime = GetDayTime(static_cast<time_t>(nowMs / 1000), latLon.m_lat, latLon.m_lon);
    dark = dayTime == DayTimeType::Night || dayTime == DayTimeType::PolarNight;
  }
  else
  {
    auto const hour = QTime::currentTime().hour();
    dark = hour < 7 || hour >= 18;
  }
  if (dark != std::exchange(m_darkOutside, dark))
    emit darkOutsideChanged();
}

void Routing::OnPositionFound()
{
  if (ResumeDrivingAtPosition())
    return;
  if (m_waitingToStart)
  {
    start();
    return;
  }
  OnPlanningPositionAvailable();
}

void Routing::OnPlanningPositionAvailable()
{
  if (m_building || m_navigating)
    return;
  if (ResumeDrivingAtPosition())
    return;
  if (m_waitingToStart && HasJourneyOrigin())
  {
    start();
    return;
  }
  if (!active() || !CurrentRouteOrigin())
    return;
  if (EnsureDefaultStart())
    OnPointsChanged();
  else if (m_waitingForPosition)
    Build();
}

bool Routing::RefreshAreaStart()
{
  if (!m_navigating || !m_startedFromArea || m_aligning || m_building || !HasStreetPosition())
    return false;

  // Reuse the chosen profile and all waypoints. BuildRoute resolves the
  // My position point from the new fix. Do not tear down the journey UI.
  m_aligning = true;
  BuildCurrent(false);
  return true;
}

void Routing::FinishAreaStart()
{
  if (!std::exchange(m_aligning, false) || !m_navigating)
    return;
  if (!m_built)
  {
    // Let the route panel present missing maps or a routing error.
    LeaveNavigation();
    return;
  }
  if (!HasStreetPosition())
  {
    // The new route has arrived but the fix expired during the rebuild.
    // Replace the previous summary and keep waiting for a measured point.
    m_navigation.clear();
    ShowPlannedNavigation();
    return;
  }
  cancelGuidance();
  m_startedFromArea = false;
  m_framework.GetRoutingManager().FollowRoute();
  UpdateVoiceLocale();
  SaveRouteForRestart();
  UpdateNavigation(-1.0);
}

void Routing::SuspendGuidance()
{
  if (!m_navigating)
    return;
  cancelGuidance();
  // Freeze the last confirmed step and progress. Never reuse an old speed.
  m_navigation.remove("speed");
  m_navigation.remove("arrival");
  m_navigation.remove("distanceToDrivingStep");
  m_navigation.remove("areaDistance");
  m_navigation.remove("areaRemaining");
  m_areaTracker = {};
  m_navigation["planned"] = true;
  emit navigationChanged();
}

void Routing::UpdateNavigation(double speedMps)
{
  if (!m_navigating)
  {
    if (m_waitingToStart && HasJourneyOrigin())
      start();
    return;
  }
  if (m_aligning)
    return;
  UpdateDarkOutside();
  if (!HasStreetPosition())
  {
    ShowPlannedNavigation();
    UpdateAreaGuidance();
  }
  else if (!RefreshAreaStart() && !m_startedFromArea)
  {
    if (m_navigation.value("planned").toBool())
      cancelGuidance();
    UpdateLiveNavigation(speedMps);
  }
}

void Routing::ShowPlannedNavigation()
{
  if (m_navigation.isEmpty())
  {
    routing::FollowingInfo info;
    m_framework.GetRoutingManager().GetRouteFollowingInfo(info);
    m_navigation = MakeNavigation(info, -1.0);
    // Before following, the core may only supply distance and duration.
    // The ordered steps supply the arrows, never a default straight arrow.
    m_navigation.remove("turnIcon");
    if (!m_drivingSteps.isEmpty())
      m_nextDrivingStep = 0;
  }
  if (!m_navigation.value("planned").toBool())
    SuspendGuidance();
}

int Routing::AreaStep() const
{
  return m_navigation.value("areaStep", std::max(0, m_nextDrivingStep)).toInt();
}

void Routing::UpdateAreaGuidance()
{
  if (m_drivingSteps.isEmpty() || m_building || m_aligning)
    return;
  auto const fix = m_routeOrigin();
  auto const stamp = fix.value("received").toDouble();
  auto const accuracy = fix.value("accuracy").toDouble();
  auto const now = QDateTime::currentMSecsSinceEpoch();
  if (!positioning::CanStartFromEstimate(stamp, accuracy, now))
    return;

  // Speak the initial instruction once, even when the network supplied
  // only a cached start. The announced prefix distinguishes a route preview.
  if (m_startedFromArea && !m_navigation.contains("areaStep"))
  {
    m_navigation["areaStep"] = 0;
    SpeakAreaStep(0, false);
    emit navigationChanged();
  }
  if (!m_guidancePositionReady() || fix.value("planningOnly").toBool() ||
      !positioning::Fresh(stamp, now, positioning::kGuidanceAgeMs) ||
      accuracy <= positioning::kGuidanceAccuracyM)
    return;

  auto const & manager = m_framework.GetRoutingManager();
  if (!manager.IsRouteValid())
    return;
  auto const & path = manager.GetRoutePolyline();
  if (!path.IsValid())
    return;
  auto const lat = fix.value("lat").toDouble();
  auto const centre = mercator::FromLatLon(lat, fix.value("lon").toDouble());
  double const scale = mercator::Bounds::kMetersInDegree * std::cos(lat * 0.017453292519943295);
  auto const match = area::Locate(path.GetPolyline().GetPoints(), path.GetSegDistanceMeters(),
                                  m_drivingStepEnds, centre, scale, accuracy);
  int const current = AreaStep();
  double const maxSpeed = routerType() == Pedestrian ? 4.0 : routerType() == Bicycle ? 25.0 : 70.0;
  bool const moving = m_areaTracker.Observe(match, stamp, now, accuracy, current, maxSpeed);
  if (!match || match->step < current || (match->step != current && !moving))
  {
    m_navigation.remove("areaRemaining");
    if (m_navigation.remove("areaDistance"))
      emit navigationChanged();
    return;
  }

  // This cursor is independent of route matching, stop completion and recording.
  // Never claim arrival, give a last-second command or infer a new road here.
  if (match->step > current)
  {
    m_navigation["areaStep"] = match->step;
    m_navigation.remove("reviewStep");
    SpeakAreaStep(match->step, true);
  }
  auto const estimate = [](double distance)
  {
    auto const rounded = std::max(100.0, std::round(distance / 100.0) * 100.0);
    return QStringLiteral("≈ ") + ToQString(platform::Distance::CreateFormatted(rounded).ToString());
  };
  m_navigation["areaDistance"] = estimate(match->remaining);
  m_navigation["areaRemaining"] = estimate(path.GetSegDistanceMeters().back() - match->along);
  emit navigationChanged();
}

void Routing::SpeakAreaStep(int index, bool moving)
{
  if (!m_navigating || m_aligning || !m_navigation.value("planned").toBool() ||
      index < 0 || index >= m_drivingSteps.size() || !voiceEnabled() || !roadVoiceAvailable())
    return;
  auto const row = m_drivingSteps.at(index).toMap();
  auto const language = voiceLanguage();
  QString prompt;
  if (row.value("destination").toBool())
  {
    // The engine's final text says that the user has arrived.
    prompt = voiceText(QStringLiteral("cmf_to_placeholder"), {});
    if (prompt.isEmpty()) prompt = Localized("destination");
  }
  else if (language == m_stepLocale)
  {
    prompt = row.value("instruction").toString();
  }
  else
  {
    // The voice and interface can use different languages. Translate once per route.
    if (language != m_spokenStepLocale)
    {
      m_spokenSteps.clear();
      auto const steps = m_framework.GetRoutingManager().GetRouteTurnsForDisplay(language.toStdString());
      for (auto const & step : steps)
        m_spokenSteps.append(ToQString(step.m_textualInstruction));
      m_spokenStepLocale = language;
    }
    prompt = m_spokenSteps.value(index);
  }
  if (prompt.isEmpty()) prompt = row.value("street").toString();
  if (prompt.isEmpty()) return;
  QString prefix;
  if (moving) prefix = voiceText(QStringLiteral("cmf_location_approximate_label"), {});
  if (prefix.isEmpty()) prefix = voiceText(QStringLiteral("cmf_driving_overview"), {});
  if (prefix.isEmpty()) prefix = Localized("cmf_driving_overview");
  SpeakGuidance({prefix + QStringLiteral(". ") + prompt});
}

void Routing::reviewTurn(int index)
{
  if (!m_navigating || m_aligning || !m_navigation.value("planned").toBool() ||
      index < 0 || index >= m_drivingSteps.size())
    return;
  if (index == AreaStep())
    m_navigation.remove("reviewStep");
  else
    m_navigation["reviewStep"] = index;
  emit navigationChanged();
  SpeakAreaStep(index, false);
}

void Routing::UpdateLiveNavigation(double speedMps)
{
  auto & manager = m_framework.GetRoutingManager();
  // Before the finish check, so that the arrival is announced. Also when muted, as on Android: it updates the
  // turn after the next one.
  std::vector<std::string> notifications;
  manager.GenerateNotifications(notifications, announceStreets());
  if (voiceEnabled() && roadVoiceAvailable())
  {
    QStringList texts;
    for (auto const & text : notifications)
      if (!text.empty()) texts.append(QString::fromStdString(text));
    if (!texts.isEmpty()) m_lastGuidance = texts;
    SpeakGuidance(texts);
  }
  // The core takes the speed cameras setting into account.
  if (manager.GetSpeedCamManager().ShouldPlayBeepSignal())
    m_beep.Play(SailfishApp::pathTo(QStringLiteral("sounds/speed_cams_beep.wav")).toLocalFile());
  if (manager.IsRouteFinished())
  {
    // Without stopping the voice, so that the arrival is heard.
    EndNavigation();
    emit routeArrived();
    return;
  }

  routing::FollowingInfo info;
  manager.GetRouteFollowingInfo(info);
  if (!info.IsValid())
    return;

  if (routerType() == Vehicle)
  {
    auto const now = QDateTime::currentMSecsSinceEpoch();
    bool const passedStop = info.m_indexOfNextStop >= 0 && info.m_indexOfNextStop != m_savedNextStop;
    if (passedStop || now < m_drivingSavedAt || now - m_drivingSavedAt >= kDrivingCheckpointIntervalMs)
    {
      m_savedNextStop = info.m_indexOfNextStop;
      SaveRouteForRestart();
    }
  }
  m_navigation = MakeNavigation(info, speedMps);
  UpdateDrivingProgress();
  emit navigationChanged();
}

QVariantMap Routing::MakeNavigation(routing::FollowingInfo const & info, double speedMps) const
{
  auto & manager = m_framework.GetRoutingManager();
  auto const units = measurement_utils::GetMeasurementUnits();
  bool const pedestrian = routerType() == Pedestrian;

  QVariantMap nav;
  nav["turnIcon"] = pedestrian ? TurnIcon(info.m_pedestrianTurn) : TurnIcon(info.m_turn);
  // Shown over the roundabout arrow like on Android; 0 otherwise.
  bool const roundabout = !pedestrian && IsRoundabout(info.m_turn);
  nav["roundaboutExit"] = roundabout ? static_cast<int>(info.m_exitNum) : 0;
  nav["distanceToTurn"] = QString::fromStdString(info.m_distToTurn.ToString());
  nav["street"] = QString::fromStdString(info.m_nextStreetName);
  nav["streetParts"] = StreetParts(info);
  nav["nextTurnIcon"] =
      !pedestrian && info.m_nextTurn != routing::turns::CarDirection::None ? TurnIcon(info.m_nextTurn) : QString();
  nav["distanceLeftValue"] = QString::fromStdString(info.m_distToTarget.GetDistanceString());
  nav["distanceLeftUnits"] = QString::fromStdString(info.m_distToTarget.GetUnitsString());
  int const minutes = (info.m_time + 59) / 60;
  nav["hoursLeft"] = minutes / 60;
  nav["minutesLeft"] = minutes % 60;
  nav["hourUnits"] = Localized("hour");
  nav["minuteUnits"] = Localized("minute");
  nav["arrival"] = ArrivalIn(info.m_time);
  // Without a speed the last one stays shown, as on Android.
  nav["speed"] = speedMps >= 0 ? QString::fromStdString(measurement_utils::FormatSpeedNumeric(speedMps, units))
                               : m_navigation.value(QStringLiteral("speed"));
  nav["speedUnits"] = QString::fromStdString(platform::GetLocalizedSpeedUnits(units));
  nav["speedLimitExceeded"] = info.m_speedLimitMps > 0 && speedMps > info.m_speedLimitMps;
  nav["speedLimit"] = info.m_speedLimitMps > 0
                        ? QString::fromStdString(measurement_utils::FormatSpeedNumeric(info.m_speedLimitMps, units))
                        : QString();
  nav["speedCamLimitExceeded"] = manager.IsSpeedCamLimitExceeded();
  nav["lanes"] = Lanes(info.m_lanes);
  nav["progress"] = info.m_completionPercent / 100.0;
  return nav;
}

void Routing::routeFromPlace()
{
  RouteMarkData point;
  if (!TakePlacePoint(point))
    return;
  emit routeReplacementRequested();
  close();
  point.m_pointType = RouteMarkType::Start;
  AddPoint(std::move(point));
  emit endpointRequested(Finish);
}

void Routing::routeToPlace()
{
  RouteMarkData point;
  if (!TakePlacePoint(point))
    return;
  emit routeReplacementRequested();
  close();
  point.m_pointType = RouteMarkType::Finish;
  AddPoint(std::move(point));
  auto const points = m_framework.GetRoutingManager().GetRoutePoints();
  if (points.empty() || points.front().m_pointType != RouteMarkType::Start)
    emit endpointRequested(Start);
}

void Routing::addStopFromPlace()
{
  if (!canAddStop())
  {
    emit message(Localized("routing_max_stops_reached"));
    return;
  }
  AddPlacePoint(Intermediate);
}

void Routing::setStartToMyPosition()
{
  m_useDefaultStart = false;
  RouteMarkData start;
  start.m_pointType = RouteMarkType::Start;
  start.m_isMyPosition = true;
  if (auto const position = CurrentRouteOrigin())
    start.m_position = *position;
  m_framework.GetRoutingManager().AddRoutePoint(std::move(start), false /* optimize */);
  OnPointsChanged();
}

void Routing::AddPlacePoint(int type)
{
  RouteMarkData point;
  if (!TakePlacePoint(point))
    return;
  point.m_pointType = static_cast<RouteMarkType>(type);
  AddPoint(std::move(point));
}

bool Routing::TakePlacePoint(RouteMarkData & point)
{
  if (!m_framework.HasPlacePageInfo())
    return false;
  auto const & info = m_framework.GetCurrentPlacePageInfo();
  point.m_title = info.GetTitle();
  point.m_subTitle = info.GetSubtitle();
  point.m_isMyPosition = info.IsMyPosition();
  point.m_position = info.GetMercator();
  // The route panel takes the place of the place page.
  m_framework.DeactivateMapSelection();
  return true;
}

void Routing::AddPoint(RouteMarkData && point)
{
  auto & manager = m_framework.GetRoutingManager();
  auto const type = point.m_pointType;
  if (type == RouteMarkType::Start)
    m_useDefaultStart = false;
  manager.AddRoutePoint(std::move(point), false /* reorderIntermediatePoints */);
  if (journeyOptimization() && type == RouteMarkType::Intermediate) ReorderWaypoints(false);

  OnPointsChanged();
}

bool Routing::EnsureDefaultStart()
{
  if (!m_useDefaultStart || m_navigating || (modeSelected() && routerType() == Ruler))
    return false;
  auto & manager = m_framework.GetRoutingManager();
  auto const points = manager.GetRoutePoints();
  if (points.empty() || points.front().m_pointType == RouteMarkType::Start ||
      points.back().m_pointType != RouteMarkType::Finish)
    return false;
  // The core allows only one My Position mark; keep an explicitly chosen one.
  if (std::any_of(points.begin(), points.end(), [](RouteMarkData const & point)
      { return point.m_isMyPosition; }))
    return false;
  auto const position = CurrentRouteOrigin();
  if (!position)
    return false;
  RouteMarkData start;
  start.m_pointType = RouteMarkType::Start;
  start.m_isMyPosition = true;
  start.m_position = *position;
  manager.AddRoutePoint(std::move(start), false /* reorderIntermediatePoints */);
  return true;
}

void Routing::startPick(int type, int index)
{
  m_pickType = type;
  m_pickIndex = index;
  emit pickChanged();
}

void Routing::cancelPick()
{
  if (m_pickType < 0)
    return;
  m_pickType = -1;
  m_pickIndex = -1;
  emit pickChanged();
}

void Routing::PickPoint(RouteMarkData && point)
{
  if (m_pickType < 0)
    return;
  auto & manager = m_framework.GetRoutingManager();
  auto const points = manager.GetRoutePoints();
  auto const index = m_pickIndex;
  point.m_pointType = static_cast<RouteMarkType>(m_pickType);
  cancelPick();

  // A replaced stop keeps its place in the route.
  if (point.m_pointType == RouteMarkType::Intermediate && index >= 0 && index < static_cast<int>(points.size()))
  {
    auto const & old = points[static_cast<size_t>(index)];
    // Removed, then inserted at its index without reordering the stops. Adding "My position" also removes it from
    // elsewhere in the route.
    manager.RemoveRoutePoint(old.m_pointType, old.m_intermediateIndex);
    point.m_intermediateIndex = old.m_intermediateIndex;
    manager.AddRoutePoint(std::move(point), false /* reorderIntermediatePoints */);
    OnPointsChanged();
    return;
  }
  if (point.m_pointType == RouteMarkType::Intermediate && !canAddStop())
  {
    emit message(Localized("routing_max_stops_reached"));
    return;
  }
  AddPoint(std::move(point));
}

void Routing::pickPlace()
{
  RouteMarkData point;
  if (TakePlacePoint(point))
    PickPoint(std::move(point));
}

bool Routing::pickNamedPoint(QVariantMap const & point)
{
  bool latOk = false, lonOk = false;
  double const lat = point.value("lat").toDouble(&latOk), lon = point.value("lon").toDouble(&lonOk);
  if (m_pickType < 0 || !latOk || !lonOk || !std::isfinite(lat) || !std::isfinite(lon) ||
      std::abs(lat) > 85.0 || std::abs(lon) > 180.0)
    return false;
  RouteMarkData data;
  data.m_position = mercator::FromLatLon(lat, lon);
  data.m_title = point.value("name").toString().left(240).toStdString();
  data.m_isMyPosition = m_pickType == Start && point.value("myPosition").toBool();
  if (data.m_isMyPosition)
  {
    auto const current = CurrentRouteOrigin();
    if (!current) return false;
    data.m_position = *current;
  }
  m_framework.DeactivateMapSelection();
  PickPoint(std::move(data));
  return true;
}

void Routing::pickPosition(double lat, double lon)
{
  RouteMarkData point;
  point.m_position = mercator::FromLatLon(lat, lon);
  point.m_title = m_framework.GetAddressAtPoint(point.m_position).FormatAddress();
  if (point.m_title.empty())
    point.m_title = FormatLatLon(lat, lon).toStdString();
  PickPoint(std::move(point));
}

void Routing::pickMyPosition()
{
  RouteMarkData point;
  point.m_isMyPosition = true;
  auto const position = CurrentRouteOrigin();
  if (!position && m_pickType != Start)
    return;
  if (position)
    point.m_position = *position;
  PickPoint(std::move(point));
}

bool Routing::routeToSavedPlace(int type, QVariantMap const & point)
{
  bool latOk = false, lonOk = false;
  double const lat = point.value("lat").toDouble(&latOk), lon = point.value("lon").toDouble(&lonOk);
  if (type < Vehicle || type > Transit || !latOk || !lonOk || !std::isfinite(lat) || !std::isfinite(lon) || std::abs(lat) > 85 || std::abs(lon) > 180)
    return false;
  emit routeReplacementRequested();
  close();
  auto & manager = m_framework.GetRoutingManager();
  m_useDefaultStart = true;
  UseRouter(type);
  RouteMarkData finish;
  finish.m_pointType = RouteMarkType::Finish;
  finish.m_title = point.value("name").toString().toStdString();
  finish.m_position = mercator::FromLatLon(lat, lon);
  manager.AddRoutePoint(std::move(finish), false);
  m_framework.DeactivateMapSelection();
  OnPointsChanged();
  auto const points = manager.GetRoutePoints();
  if (points.empty() || points.front().m_pointType != RouteMarkType::Start)
    emit endpointRequested(Start);
  return true;
}

void Routing::repeatGuidance()
{
  if (m_navigating && m_navigation.value("planned").toBool())
  {
    SpeakAreaStep(m_navigation.value("reviewStep", AreaStep()).toInt(), false);
    return;
  }
  if (voiceEnabled() && !m_lastGuidance.isEmpty() && (!m_navigating || HasStreetPosition()))
    SpeakGuidance(m_lastGuidance);
}

void Routing::planRoute(int routerType, QVariantList const & points)
{
  if (points.size() < 2)
    return;
  m_journeyOptionsType=-1;
  m_journeyOptimize.reset();
  emit optionsChanged();
  if (m_navigating)
    EndNavigation();
  auto & manager = m_framework.GetRoutingManager();
  manager.CloseRouting(true /* removeRoutePoints */);
  m_useDefaultStart = false;
  UseRouter(routerType);
  for (int i = 0; i < points.size(); ++i)
  {
    auto const point = points[i].toMap();
    RouteMarkData data;
    data.m_pointType = i == 0                 ? RouteMarkType::Start
                     : i + 1 == points.size() ? RouteMarkType::Finish
                                              : RouteMarkType::Intermediate;
    data.m_intermediateIndex = static_cast<size_t>(std::max(0, i - 1));
    data.m_title = point["name"].toString().toStdString();
    data.m_position = mercator::FromLatLon(point["lat"].toDouble(), point["lon"].toDouble());
    data.m_isMyPosition = i == 0 && point.value("myPosition").toBool();
    if (data.m_isMyPosition) if (auto const current = CurrentRouteOrigin()) data.m_position = *current;
    manager.AddRoutePoint(std::move(data), false /* optimize */);
  }
  m_framework.DeactivateMapSelection();
  OnPointsChanged();
}

void Routing::removePoint(int index)
{
  auto const points = m_framework.GetRoutingManager().GetRoutePoints();
  if (index < 0 || index >= static_cast<int>(points.size()))
    return;
  auto const & point = points[static_cast<size_t>(index)];
  if (point.m_pointType == RouteMarkType::Start)
    m_useDefaultStart = false;
  m_framework.GetRoutingManager().RemoveRoutePoint(point.m_pointType, point.m_intermediateIndex);
  OnPointsChanged();
}

void Routing::removePlacePoint()
{
  if (!m_framework.HasPlacePageInfo() || !m_framework.GetCurrentPlacePageInfo().IsRoutePoint())
    return;
  auto const & info = m_framework.GetCurrentPlacePageInfo();
  if (info.GetRouteMarkType() == RouteMarkType::Start)
    m_useDefaultStart = false;
  m_framework.GetRoutingManager().RemoveRoutePoint(info.GetRouteMarkType(), info.GetIntermediateIndex());
  m_framework.DeactivateMapSelection();
  OnPointsChanged();
}

void Routing::avoidRoad(int road)
{
  m_framework.DeactivateMapSelection();
  applyJourneyOptions(journeyAvoidRoads()|road,journeyOptimization());
}

void Routing::movePoint(int from, int to)
{
  auto & manager = m_framework.GetRoutingManager();
  auto const count = static_cast<int>(manager.GetRoutePointsCount());
  if (from < 0 || to < 0 || from >= count || to >= count || from == to)
    return;
  m_useDefaultStart = false;
  manager.MoveRoutePoint(static_cast<size_t>(from), static_cast<size_t>(to));
  OnPointsChanged();
}

bool Routing::routeOptimization() const
{
  return LoadSetting("AtlasFishWaypointOptimization", false);
}

void Routing::setRouteOptimization(bool enabled)
{
  settings::Set("AtlasFishWaypointOptimization", enabled);
  emit optionsChanged();
}

bool Routing::canReverse() const
{
  auto const points = m_framework.GetRoutingManager().GetRoutePoints();
  return !m_building && points.size() >= 2 && points.front().m_pointType == RouteMarkType::Start &&
         points.back().m_pointType == RouteMarkType::Finish;
}

void Routing::stopNavigation()
{
  close();
}

bool Routing::ReorderWaypoints(bool reverse)
{
  if (m_navigating) return false;
  auto & manager = m_framework.GetRoutingManager();
  auto points = manager.GetRoutePoints();
  if (points.size() < 2 || points.front().m_pointType != RouteMarkType::Start || points.back().m_pointType != RouteMarkType::Finish) return false;
  std::vector<std::size_t> order;
  if (reverse) order = atlasfish::route_order::Reverse(points.size());
  else
  {
    std::vector<atlasfish::route_order::Point> geographic;
    for (auto const & point : points)
    {
      auto pos = point.m_position;
      if (point.m_isMyPosition)
      {
        auto const fix = CurrentRouteOrigin();
        if (!fix) return false;
        pos = *fix;
      }
      auto const ll = mercator::ToLatLon(pos);
      geographic.push_back({ll.m_lat, ll.m_lon});
    }
    order = atlasfish::route_order::Optimise(geographic);
  }
  bool changed = false;
  for (std::size_t i = 0; i < order.size(); ++i) changed |= order[i] != i;
  if (!changed) return false;
  manager.CloseRouting(true /* removeRoutePoints */);
  for (std::size_t i = 0; i < order.size(); ++i)
  {
    auto point = points[order[i]];
    point.m_pointType = i == 0 ? RouteMarkType::Start : i + 1 == order.size() ? RouteMarkType::Finish : RouteMarkType::Intermediate;
    point.m_intermediateIndex = i == 0 ? 0 : i - 1;
    manager.AddRoutePoint(std::move(point), false /* reorderIntermediatePoints */);
  }
  return true;
}

void Routing::reverseRoute()
{
  if (!canReverse()) return;
  cancelPick();
  m_startWhenBuilt = false;
  if (m_navigating)
  {
    StopGuidance();
    LeaveNavigation();
  }
  if (ReorderWaypoints(true))
  {
    m_useDefaultStart = false;
    OnPointsChanged();
  }
}

void Routing::applyOptions(int previousAvoidRoads)
{
  applyOptions(previousAvoidRoads, routeOptimization());
}

void Routing::applyOptions(int previousAvoidRoads, bool previousRouteOptimization)
{
  if (!active() || m_navigating) return;
  if (routeOptimization() && !previousRouteOptimization && ReorderWaypoints(false)) OnPointsChanged();
  else if (avoidRoads() != previousAvoidRoads) Build();
}

void Routing::downloadMissingMaps()
{
  for (auto const & id : m_missingMaps)
    m_framework.GetStorage().DownloadNode(id.toStdString());
}

void Routing::cancelMissingMaps()
{
  for (auto const & id : m_missingMaps)
    m_framework.GetStorage().CancelDownloadNode(id.toStdString());
}

void Routing::saveRoute()
{
  if (!m_built || m_routeSaved)
    return;
  // The chart mark would stay on the saved track.
  ClearElevationActivePoint();
  m_framework.SaveRoute();
  m_routeSaved = true;
  emit stateChanged();
}

void Routing::setElevationActivePoint(double distance)
{
  auto const point = RoutePointAtDistance(distance);
  auto engine = m_framework.GetDrapeEngine();
  if (!point || !engine)
    return;
  engine->SelectObject(df::SelectionShape::ESelectedObject::OBJECT_TRACK, *point, FeatureID(), false /* isAnim */,
                       false /* isGeometrySelectionAllowed */, true /* isSelectionShapeVisible */);
  m_elevationActivePoint = distance;
  emit elevationActivePointChanged();
}

std::optional<m2::PointD> Routing::RoutePointAtDistance(double distance) const
{
  auto const & manager = m_framework.GetRoutingManager();
  if (!manager.IsRouteBuilt())
    return {};
  auto const & route = manager.GetRoutePolyline();
  auto const & points = route.GetPolyline().GetPoints();
  // From the start to the end of each segment.
  auto const & segmentEnds = route.GetSegDistanceMeters();
  double segmentStart = 0;
  for (size_t i = 0; i < segmentEnds.size() && i + 1 < points.size(); ++i)
  {
    if (distance <= segmentEnds[i])
    {
      double const segmentLength = segmentEnds[i] - segmentStart;
      double const t = segmentLength > 0 ? (distance - segmentStart) / segmentLength : 0;
      return points[i] + (points[i + 1] - points[i]) * t;
    }
    segmentStart = segmentEnds[i];
  }
  return {};
}

void Routing::ClearElevationActivePoint()
{
  if (m_elevationActivePoint < 0)
    return;
  // A place tapped since owns the selection now.
  if (auto engine = m_framework.GetDrapeEngine(); engine && !m_framework.HasPlacePageInfo())
    engine->DeselectObject(false /* restoreViewport */);
  m_elevationActivePoint = -1;
  emit elevationActivePointChanged();
}

void Routing::LoadElevation()
{
  // Car routes have no altitudes, like on Android; the ruler has no roads.
  auto const type = routerType();
  RoutingManager::DistanceAltitude altitudes;
  if (type == Vehicle || type == Ruler || !m_framework.GetRoutingManager().GetRouteAltitudesAndDistancesM(altitudes) ||
      altitudes.GetSize() < 2)
    return;

  // Simplified as for the Android chart, which also takes the ascent and descent from it.
  altitudes.Simplify();
  uint32_t ascent = 0;
  uint32_t descent = 0;
  altitudes.CalculateAscentDescent(ascent, descent);
  auto const [minIt, maxIt] = std::minmax_element(altitudes.m_altitudes.begin(), altitudes.m_altitudes.end());
  m_elevation = ElevationChart(altitudes.m_distances, altitudes.m_altitudes, *minIt, *maxIt);
  m_ascentDescent = QStringLiteral("↗\u00A0%1 ↘\u00A0%2")
                        .arg(QString::fromStdString(platform::Distance::FormatAltitude(ascent)),
                             QString::fromStdString(platform::Distance::FormatAltitude(descent)));
}

void Routing::CloseRoute()
{
  SetWaitingToStart(false);
  m_lastGuidance.clear();
  cancelPick();
  m_startWhenBuilt = false;
  SetDrivingRecoveryPending(false);
  settings::Set(kDrivingRecoveryTime, int64_t{0});
  m_useDefaultStart = true;
  m_framework.GetRoutingManager().CloseRouting(true /* removeRoutePoints */);
  m_framework.GetRoutingManager().DeleteSavedRoutePoints();
  if (std::exchange(m_modeSelected, false))
    emit routerTypeChanged();
  ResetAlternatives();
  m_journeyOptionsType=-1;
  m_journeyOptimize.reset();
  emit optionsChanged();
  m_building = false;
  ++m_resultGeneration;
  ClearResult();
  emit pointsChanged();
  emit stateChanged();
}

void Routing::ClearResult()
{
  m_built = false;
  m_routeSaved = false;
  m_optionsError = false;
  m_waitingForPosition = false;
  m_summary.clear();
  m_arrival.clear();
  m_walkingDistance.clear();
  m_transitSteps.clear();
  m_drivingSteps.clear();
  m_drivingStepEnds.clear();
  m_areaTracker = {};
  m_spokenSteps.clear();
  m_spokenStepLocale.clear();
  m_nextDrivingStep = -1;
  m_missingMaps.clear();
  m_elevation.clear();
  m_ascentDescent.clear();
  ClearElevationActivePoint();
  SetError({}, {});
}

void Routing::OnPointsChanged()
{
  SetWaitingToStart(false);
  SetDrivingRecoveryPending(false);
  EnsureDefaultStart();
  emit pointsChanged();
  if (!active())
  {
    close();
    return;
  }
  Build();
}

void Routing::ResetAlternatives()
{
  m_alternativeWatchdog.stop();
  RoutingOptions::ClearTemporaryOptions();
  m_alternatives.clear();
  m_pendingMasks.clear();
  m_alternativePhase = AlternativePhase::Idle;
  m_activeMask = 0;
  m_selectedAlternative = m_requestedAlternative = -1;
}

QVariantList Routing::alternatives() const
{
  QVariantList result;
  for (auto const & a : m_alternatives) result.append(a.presentation);
  return result;
}

void Routing::Build()
{
  if (!modeSelected())
    return;
  // Editing a route or changing modes resets the comparison. If Start moves the origin,
  // keep the selected route's profile for the rebuilt guidance route.
  auto const retained = m_startWhenBuilt && m_selectedAlternative >= 0 ? m_activeMask : -1;
  ResetAlternatives();
  auto const vehicle = OptionsVehicle(routerType());
  if (vehicle)
  {
    m_activeMask = retained >= 0 ? retained : journeyAvoidRoads();
    if (retained >= 0 || m_journeyOptionsType==routerType()) RoutingOptions::SetTemporaryOptions(*vehicle, static_cast<RoutingOptions::OptionType>(m_activeMask));
    if (!m_startWhenBuilt && !m_navigating && m_framework.GetRoutingManager().GetRoutePointsCount() == 2)
      m_alternativePhase = AlternativePhase::Base;
  }
  BuildCurrent(false);
}

void Routing::CaptureAlternative()
{
  auto const & manager = m_framework.GetRoutingManager();
  routing::FollowingInfo info;
  manager.GetRouteFollowingInfo(info);
  int seconds = routerType() == Transit ? static_cast<int>(manager.GetTransitRouteInfo().m_totalTimeInSec) : static_cast<int>(info.m_time);
  if (seconds <= 0) return;
  auto const & points = manager.GetRoutePolyline().GetPolyline().GetPoints();
  if (points.size() < 2) return;
  // Compare samples at equal fractions of travelled distance, not raw vertex counts.
  std::vector<double> cumulative{0.0};
  cumulative.reserve(points.size());
  for (size_t i=1; i<points.size(); ++i)
    cumulative.push_back(cumulative.back()+mercator::DistanceOnEarth(points[i-1],points[i]));
  if (!std::isfinite(cumulative.back()) || cumulative.back() <= 0.0) return;
  Alternative candidate;
  candidate.mask=m_activeMask;
  candidate.seconds=seconds;
  for (int i=0;i<=24;++i)
  {
    double const d=cumulative.back()*i/24.0;
    size_t const j=static_cast<size_t>(std::lower_bound(cumulative.begin(),cumulative.end(),d)-cumulative.begin());
    if (j==0 || j>=points.size()) candidate.geometry.push_back(j==0?points.front():points.back());
    else
    {
      double const length=cumulative[j]-cumulative[j-1];
      double const t=length>0?(d-cumulative[j-1])/length:0;
      candidate.geometry.emplace_back(points[j-1].x+t*(points[j].x-points[j-1].x),points[j-1].y+t*(points[j].y-points[j-1].y));
    }
  }
  if (!m_alternatives.empty() && seconds > m_alternatives.front().seconds*1.65+180) return;
  for (auto const & previous : m_alternatives)
  {
    int different=0;
    double farthest=0;
    for (size_t i=1;i+1<candidate.geometry.size();++i)
    {
      double const delta=mercator::DistanceOnEarth(candidate.geometry[i],previous.geometry[i]);
      if (delta>35) ++different;
      farthest=std::max(farthest,delta);
    }
    if (different<2 || farthest<60) return;
  }
  QString const duration=FormatDuration(seconds);
  QString const distance=QString::fromStdString(info.m_distToTarget.ToString());
  candidate.presentation=QVariantMap{{"seconds",seconds},{"headline",duration},{"arrival",m_arrival},
    {"distance",distance},{"walkingDistance",m_walkingDistance},{"steps",m_transitSteps},{"ascentDescent",m_ascentDescent}};
  m_alternatives.push_back(std::move(candidate));
}

void Routing::NextAlternative()
{
  if (m_pendingMasks.empty()) { FinalizeAlternatives(); return; }
  auto const vehicle=OptionsVehicle(routerType());
  if (!vehicle) { ResetAlternatives(); emit stateChanged(); return; }
  m_activeMask=m_pendingMasks.front();
  m_pendingMasks.erase(m_pendingMasks.begin());
  m_alternativePhase=AlternativePhase::Collecting;
  RoutingOptions::SetTemporaryOptions(*vehicle,static_cast<RoutingOptions::OptionType>(m_activeMask));
  BuildCurrent(true);
}

void Routing::FinalizeAlternatives()
{
  if (m_alternatives.empty()) { ResetAlternatives(); emit stateChanged(); return; }
  std::stable_sort(m_alternatives.begin(),m_alternatives.end(),[](Alternative const & a,Alternative const & b){return a.seconds<b.seconds;});
  m_alternativePhase=AlternativePhase::Idle;
  if (m_built && m_alternatives.front().mask==m_activeMask)
  {
    m_selectedAlternative=0;
    emit stateChanged();
    return;
  }
  selectAlternative(0);
}

void Routing::selectAlternative(int index)
{
  if (m_building || m_navigating || index<0 || index>=static_cast<int>(m_alternatives.size()) || index==m_selectedAlternative) return;
  auto const vehicle=OptionsVehicle(routerType());
  if (!vehicle) return;
  m_requestedAlternative=index;
  m_activeMask=m_alternatives[index].mask;
  m_alternativePhase=AlternativePhase::Selecting;
  RoutingOptions::SetTemporaryOptions(*vehicle,static_cast<RoutingOptions::OptionType>(m_activeMask));
  BuildCurrent(true);
}

void Routing::BuildCurrent(bool candidate)
{
  auto & manager = m_framework.GetRoutingManager();
  // An edit supersedes any in-flight alignment. During automatic alignment
  // retain the overview, planned steps and navigation controls until the result.
  if (m_navigating && (!m_aligning || m_building))
  {
    StopGuidance();
    LeaveNavigation();
  }
  ++m_resultGeneration;
  if (!m_aligning)
    ClearResult();
  auto const points = manager.GetRoutePoints();
  bool const needsPosition = std::any_of(points.begin(), points.end(), [](auto const & point)
  {
    return point.m_isMyPosition;
  });
  auto const origin = needsPosition ? CurrentRouteOrigin() : std::nullopt;
  m_needsBetterOrigin = needsPosition && !HasJourneyOrigin();
  m_builtFromArea = needsPosition && !m_needsBetterOrigin && !HasStreetPosition();
  if (needsPosition && !origin)
  {
    // Arm the retry synchronously. A queued NoCurrentPosition result used
    // to race the first fix and miss it until a second fix arrived.
    if (m_aligning)
    {
      LeaveNavigation();
      ClearResult();
    }
    m_building = false;
    m_waitingForPosition = true;
    manager.CloseRouting(false /* keep route points */);
    ResetAlternatives();
    emit stateChanged();
    return;
  }
  // Voice discovery is separate from route comparison; no repeated D-Bus scans per candidate.
  if (m_startWhenBuilt && !candidate && LoadSetting(kVoiceEnabledSetting, true)) m_voice->Refresh();
  manager.SetRouter(routing::GetLastUsedRouter());
  m_building = true;
  m_buildCancelled = false;
  emit stateChanged();
  if (candidate)
    m_alternativeWatchdog.start(12000);
  manager.BuildRoute(candidate ? 8 : routing::RouterDelegate::kNoTimeout, origin);
  // E.g. fewer than two points or two at the same place: the core closes the route without building it.
  if (m_buildCancelled)
  {
    m_alternativeWatchdog.stop();
    m_building = false;
    if (m_aligning)
    {
      LeaveNavigation();
      ClearResult();
    }
    ResetAlternatives();
    emit stateChanged();
  }
}

void Routing::SetError(QString const & title, QString const & message)
{
  m_errorTitle = title;
  m_errorMessage = message;
}

void Routing::OnRouteBuilt(int code, QStringList const & absentCountries)
{
  m_alternativeWatchdog.stop();
  auto const result = static_cast<RouterResultCode>(code);
  m_building = false;
  // Also reported without Build(): for reroutes and a chosen alternative route.
  ClearResult();
  // The core changes the points too, e.g. drops passed ones or adds a ruler point.
  emit pointsChanged();
  if (result == RouterResultCode::NoError || result == RouterResultCode::HasWarnings)
  {
    ASSERT_GREATER_OR_EQUAL(m_framework.GetRoutingManager().GetRoutePointsCount(), 2, ());
    SetRouteSummary();
  }
  else
  {
    SetRouteError(code, absentCountries);
  }
  // The first ordinary route must succeed before trying any alternatives. Extra attempts are
  // bounded, respect saved avoidances, and are never offered if the path is essentially identical.
  if (m_alternativePhase == AlternativePhase::Base)
  {
    if (m_built)
    {
      CaptureAlternative();
      if (!m_alternatives.empty())
      {
        std::vector<int> const extras=routerType()==Vehicle?std::vector<int>{Motorway,Toll,Ferry,Dirty}:std::vector<int>{Steps,Dirty,Ferry,Paved};
        for (int extra:extras)
        {
          if ((m_activeMask&extra)!=0 || (extra==Dirty && (m_activeMask&Paved)!=0) || (extra==Paved && (m_activeMask&Dirty)!=0)) continue;
          m_pendingMasks.push_back(m_activeMask|extra);
          if (m_pendingMasks.size()==3) break;
        }
        if (!m_pendingMasks.empty()) { NextAlternative(); return; }
        FinalizeAlternatives(); return;
      }
    }
    ResetAlternatives();
    if (m_built)
    {
      auto const vehicle = OptionsVehicle(routerType());
      if (vehicle && m_journeyOptionsType == routerType())
      {
        m_activeMask = journeyAvoidRoads();
        RoutingOptions::SetTemporaryOptions(*vehicle, static_cast<RoutingOptions::OptionType>(m_activeMask));
      }
    }
  }
  else if (m_alternativePhase == AlternativePhase::Collecting)
  {
    if (m_built) CaptureAlternative();
    NextAlternative(); return;
  }
  else if (m_alternativePhase == AlternativePhase::Selecting)
  {
    if (m_built)
    {
      m_selectedAlternative=m_requestedAlternative;
      if (m_selectedAlternative>=0 && m_selectedAlternative<static_cast<int>(m_alternatives.size()))
      {
        auto & item=m_alternatives[m_selectedAlternative].presentation;
        auto const & manager=m_framework.GetRoutingManager();
        routing::FollowingInfo info;
        manager.GetRouteFollowingInfo(info);
        int const seconds=routerType()==Transit?static_cast<int>(manager.GetTransitRouteInfo().m_totalTimeInSec):static_cast<int>(info.m_time);
        item["seconds"]=seconds;
        item["headline"]=FormatDuration(seconds);
        item["arrival"]=m_arrival;
        item["distance"]=QString::fromStdString(info.m_distToTarget.ToString());
        item["walkingDistance"]=m_walkingDistance;
        item["steps"]=m_transitSteps;
        item["ascentDescent"]=m_ascentDescent;
      }
      m_requestedAlternative=-1;
      m_alternativePhase=AlternativePhase::Idle;
    }
    else
    {
      // No stale preview or Start action after a failed selection. Restore the normal profile once.
      ResetAlternatives();
      auto const vehicle = OptionsVehicle(routerType());
      if (vehicle && m_journeyOptionsType == routerType())
      {
        m_activeMask = journeyAvoidRoads();
        RoutingOptions::SetTemporaryOptions(*vehicle, static_cast<RoutingOptions::OptionType>(m_activeMask));
      }
      BuildCurrent(false); return;
    }
  }
  // Avoided roads explain a failed route best.
  if (!m_built && !m_waitingForPosition && result != RouterResultCode::NeedMoreMaps && m_missingMaps.isEmpty() && avoidRoads() != 0)
  {
    m_optionsError = true;
    SetError(Localized("unable_to_calc_alert_title"), Localized("unable_to_calc_alert_subtitle"));
  }
  if (m_aligning)
  {
    FinishAreaStart();
    emit stateChanged();
    return;
  }
  emit stateChanged();
  if (m_waitingForPosition)
    OnPlanningPositionAvailable();
  else
  {
    bool const startAfterBuild = std::exchange(m_startWhenBuilt, false);
    if (m_built && (startAfterBuild || (m_waitingToStart && HasJourneyOrigin())))
      start();
  }
}

void Routing::SetRouteSummary()
{
  m_built = true;
  routing::FollowingInfo info;
  m_framework.GetRoutingManager().GetRouteFollowingInfo(info);
  QString const distance = QString::fromStdString(info.m_distToTarget.ToString());
  if (routerType() == Transit)
  {
    auto const transit = m_framework.GetRoutingManager().GetTransitRouteInfo();
    m_summary = FormatDuration(transit.m_totalTimeInSec);
    m_arrival = ArrivalIn(transit.m_totalTimeInSec);
    if (transit.m_totalPedestrianTimeInSec > 0)
    {
      m_walkingDistance =
          QString::fromStdString(transit.m_totalPedestrianDistanceStr + " " + transit.m_totalPedestrianUnitsSuffix);
    }
    for (auto const & step : transit.m_steps)
      m_transitSteps.append(TransitStepItem(step));
  }
  else
  {
    m_summary = routerType() == Ruler ? Localized("placepage_distance") + ": " + distance
                                      : JoinDetails({FormatDuration(info.m_time), distance});
    if (routerType() == Ruler)
      m_transitSteps = RulerSteps(m_framework.GetRoutingManager().GetRoutePoints());
    else
      m_arrival = ArrivalIn(info.m_time);
    if (routerType() == Vehicle || routerType() == Pedestrian || routerType() == Bicycle)
      LoadDrivingSteps();
    LoadElevation();
  }
}

void Routing::LoadDrivingSteps()
{
  auto locale = AppVoiceLanguage();
  if (VoiceLanguageName(locale).isEmpty())
    locale = "en";
  m_stepLocale = QString::fromStdString(locale);
  auto const steps = m_framework.GetRoutingManager().GetRouteTurnsForDisplay(locale);
  m_drivingStepEnds.reserve(steps.size());
  double distance = 0.0;
  for (auto const & step : steps)
  {
    distance += step.m_distMeters;
    m_drivingStepEnds.push_back(distance);
    bool const destination = step.m_turn == routing::turns::CarDirection::ReachedYourDestination ||
                             step.m_pedestrianTurn == routing::turns::PedestrianDirection::ReachedYourDestination;
    m_drivingSteps.append(QVariantMap{{"instruction", ToQString(step.m_textualInstruction)},
                                      {"destination", destination},
                                      {"street", ToQString(step.m_toStreetName)},
                                      {"icon", routerType() == Pedestrian ? TurnIcon(step.m_pedestrianTurn)
                                                                            : TurnIcon(step.m_turn)},
                                      {"exit", IsRoundabout(step.m_turn) ? static_cast<int>(step.m_exitNum) : 0},
                                      {"distance", ToQString(step.m_formattedDistance.ToString())}});
  }
}

void Routing::UpdateDrivingProgress()
{
  if (m_drivingStepEnds.empty() || !m_framework.GetRoutingManager().IsRouteValid())
    return;
  auto const & polyline = m_framework.GetRoutingManager().GetRoutePolyline();
  if (!polyline.IsValid())
    return;
  auto const travelled = polyline.GetDistanceFromStartMeters();
  auto const next = std::lower_bound(m_drivingStepEnds.begin(), m_drivingStepEnds.end(), travelled);
  m_nextDrivingStep = static_cast<int>(next - m_drivingStepEnds.begin());
  if (next != m_drivingStepEnds.end())
    m_navigation["distanceToDrivingStep"] = ToQString(platform::Distance::CreateFormatted(*next - travelled).ToString());
}

// Same messages as ResultCodesHelper on Android.
void Routing::SetRouteError(int code, QStringList const & absentCountries)
{
  switch (static_cast<RouterResultCode>(code))
  {
  case RouterResultCode::NoCurrentPosition:
    // No origin is not evidence that the user disabled location services.
    m_waitingForPosition = true;
    break;
  case RouterResultCode::StartPointNotFound:
    SetError(Localized("dialog_routing_change_start"), Localized("dialog_routing_start_not_determined"));
    break;
  case RouterResultCode::EndPointNotFound:
    SetError(Localized("dialog_routing_change_end"), Localized("dialog_routing_end_not_determined"));
    break;
  case RouterResultCode::IntermediatePointNotFound:
    SetError(Localized("dialog_routing_change_intermediate"), Localized("dialog_routing_intermediate_not_determined"));
    break;
  case RouterResultCode::PointsInDifferentMWM: SetError({}, Localized("routing_failed_cross_mwm_building")); break;
  case RouterResultCode::FileTooOld:
    SetError(Localized("downloader_update_maps"), Localized("downloader_mwm_migration_dialog"));
    break;
  case RouterResultCode::TransitRouteNotFoundNoNetwork: SetError({}, Localized("transit_not_found")); break;
  case RouterResultCode::TransitRouteNotFoundTooLongPedestrian:
    SetError(Localized("dialog_pedestrian_route_is_long_header"), Localized("dialog_pedestrian_route_is_long_message"));
    break;
  case RouterResultCode::NeedMoreMaps:
    m_missingMaps = absentCountries;
    SetError(Localized("dialog_routing_download_and_build_cross_route"),
             Localized("dialog_routing_download_cross_route"));
    break;
  case RouterResultCode::RouteNotFound:
  case RouterResultCode::RouteNotFoundRedressRouteError:
    m_missingMaps = absentCountries;
    if (m_missingMaps.isEmpty())
      SetError(Localized("dialog_routing_unable_locate_route"), Localized("dialog_routing_cant_build_route"));
    else
      SetError(Localized("routing_download_maps_along"), Localized("routing_requires_all_map"));
    break;
  default: SetError(Localized("dialog_routing_system_error"), Localized("dialog_routing_application_error")); break;
  }
}
}  // namespace sailfish
