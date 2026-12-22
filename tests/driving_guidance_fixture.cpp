#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sailfish/location_policy.hpp"

namespace positioning = sailfish::positioning;
using qint64 = int64_t;

namespace mercator
{
std::pair<double, double> FromLatLon(double lat, double lon) { return {lat, lon}; }
}

struct QString : std::string
{
  using std::string::string;
  bool isEmpty() const { return empty(); }
  std::string toStdString() const { return *this; }
};

#define QStringLiteral(text) QString(text)
#define LOG(level, arguments) do {} while (false)

struct QDateTime
{
  static inline int64_t now = 100000;
  static int64_t currentMSecsSinceEpoch() { return now; }
};

QString VoiceLanguageName(std::string const & language)
{
  return language == "en" || language == "pt" ? QString(language.c_str()) : QString();
}

struct Voices
{
  bool english = true;
  bool portuguese = false;
  bool nonRoad = false;
  bool Available(QString const & code) const { return code == "en" ? english : code == "pt" ? portuguese : nonRoad; }
  bool Road(QString const & code) const { return code == "en" || code == "pt"; }
};

struct ExternalVoice
{
  std::string language;
  bool IsAvailable() const { return !language.empty(); }
  std::string Language() const { return language; }
};

struct Polyline
{
  double travelled = 0;
  bool IsValid() const { return true; }
  double GetDistanceFromStartMeters() const { return travelled; }
};

struct Manager
{
  Polyline polyline;
  int points = 0;
  unsigned saved = 0;
  bool IsRouteFinished() const { return false; }
  int GetRoutePointsCount() const { return points; }
  void SaveRoutePoints() { ++saved; }
  void DeleteSavedRoutePoints() { saved = 0; }
  bool IsRouteValid() const { return true; }
  Polyline const & GetRoutePolyline() const { return polyline; }
};

struct Framework
{
  bool fixed = false;
  bool recording = false;
  Manager manager;
  unsigned modeSwitches = 0;
  unsigned pendingRequests = 0;
  unsigned approximateCenters = 0;
  unsigned measuredCenters = 0;
  unsigned backgroundTransitions = 0;
  unsigned foregroundTransitions = 0;
  bool rendering = true;
  bool GetCurrentPosition() const { return fixed; }
  bool IsTrackRecordingEnabled() const { return recording; }
  void OnLocationError(int) { fixed = false; }
  void SwitchMyPositionNextMode() { ++modeSwitches; }
  void StartPendingPositionMode() { ++pendingRequests; }
  void SetViewportCenter(std::pair<double, double> const &, int zoom)
  {
    if (zoom == -1)
      ++measuredCenters;
    else
      ++approximateCenters;
  }
  void EnterForeground() { ++foregroundTransitions; }
  void EnterBackground() { ++backgroundTransitions; }
  void SetRenderingEnabled() { rendering = true; }
  void SetRenderingDisabled(bool destroySurface) { assert(!destroySurface); rendering = false; }
  Manager & GetRoutingManager() { return manager; }
};

namespace platform
{
struct Distance
{
  static Distance CreateFormatted(double meters) { return {meters}; }
  std::string ToString() const { return std::to_string(meters); }
  double meters;
};
}

std::string ToQString(std::string const & value) { return value; }

constexpr char kDrivingRecoveryTime[] = "AtlasFishDrivingRecoveryTime";
namespace settings
{
int64_t savedAt = 0;
int64_t lastLocationMode = -1;
void Set(std::string const & key, int64_t value)
{
  if (key == kDrivingRecoveryTime)
    savedAt = value;
  else if (key == "LastLocationStateMode")
    lastLocationMode = value;
}
}

struct Routing
{
  enum { Vehicle };
  struct VoiceSelection { QString language; bool neural = false; };
  Voices packs;
  Voices neural{true, true, true};
  ExternalVoice external;
  Voices * m_voicePacks = &packs;
  Voices * m_neuralVoice = &neural;
  ExternalVoice * m_voice = &external;
  QString preferred = "pt";
  bool preferNatural = true;
  bool m_resumeDriving = false;
  int64_t m_drivingRecoveryDeadline = 120;
  bool m_startWhenBuilt = false;
  bool m_navigating = false;
  bool m_waitingToStart = false;
  unsigned planningFixes = 0;
  unsigned suspended = 0;
  void SuspendGuidance() { ++suspended; }
  bool m_built = false;
  int64_t m_drivingSavedAt = 0;
  unsigned builds = 0;
  unsigned previews = 0;
  Framework m_framework;
  std::vector<double> m_drivingStepEnds;
  int m_nextDrivingStep = -1;
  std::map<std::string, std::string> m_navigation;
  QString wantedVoiceLanguage() const { return preferred; }
  bool preferNaturalVoice() const { return preferNatural; }
  bool navigating() const { return m_navigating; }
  bool waitingToStart() const { return m_waitingToStart; }
  bool HasJourneyOrigin() const { return m_framework.fixed; }
  void OnPlanningPositionAvailable() { ++planningFixes; }
  int routerType() const { return Vehicle; }
  bool active() const { return m_framework.manager.points > 0; }
  bool drivingRecoveryPending() const { return m_resumeDriving; }
  void SetDrivingRecoveryPending(bool pending) { m_resumeDriving = pending; }
  void setStartToMyPosition() { assert(m_framework.fixed); ++builds; }
  void OnPointsChanged() { ++previews; }
  VoiceSelection SelectVoice(bool road) const;
  void SaveRouteForRestart();
  bool ResumeDrivingAtPosition();
  void UpdateDrivingProgress();
};

namespace location
{
enum TLocationError { ENoError, EDenied, ENotSupported, ETimeout, EUnknown, EGPSIsOff };
enum EMyPositionMode { NotFollowNoPosition, NotFollow, PendingPosition };

struct GpsInfo
{
  bool valid = true;
  double m_timestamp = 0;
  double m_latitude = 0;
  double m_longitude = 0;
  double m_horizontalAccuracy = 0;
  double m_speed = -1;
  double m_bearing = -1;
  double m_altitude = 0;
  double m_verticalAccuracy = -1;
  bool IsValid() const { return valid; }
};
}

struct Timer
{
  int remaining = -1;
  bool isActive() const { return remaining >= 0; }
  int remainingTime() const { return remaining; }
  void start(int timeout) { remaining = timeout; }
  void start() { remaining = 3500; }
  void stop() { remaining = -1; }
};

struct SailfishLocationService
{
  qint64 startedMs() const { return 0; }
  unsigned & connections;
  int interval = 0;
  bool active = false;
  bool satellites = false;
  bool IsActive() const { return active; }
  void PreferSatellite() { satellites = true; }
  void SetInterval(int milliseconds) { interval = milliseconds; }
  void Restart(int milliseconds)
  {
    ++connections;
    interval = milliseconds;
    active = true;
    satellites = true;
  }
  void Stop() { active = false; }
};

struct Compass
{
  void start() {}
  void stop() {}
};

constexpr int kLocationInitialRetryMs = 8000;
constexpr int kLocationMaxRetryMs = 60000;
constexpr int kLocationErrorRetryMs = 5000;
constexpr int kGuidanceReconnectMs = 12000;
constexpr int kGuidanceIntervalMs = 1000;
constexpr int kMapIntervalMs = 3000;
constexpr int kSatelliteColdStartMs = 135000;
constexpr int kBackgroundLocationGraceMs = 60000;
#define emit

QString Localized(char const * text) { return text; }

struct QVariantMap : std::map<std::string, double>
{
  using std::map<std::string, double>::map;
  struct Variant
  {
    double number;
    double toDouble() const { return number; }
    bool toBool() const { return number != 0; }
  };
  Variant value(std::string const & key) const
  {
    auto it = find(key);
    return {it == end() ? 0.0 : it->second};
  }
  bool isEmpty() const { return empty(); }
};

namespace Qt
{
enum ApplicationState { ApplicationActive, ApplicationInactive, ApplicationHidden, ApplicationSuspended };
}

struct QWindow
{
  enum Visibility { Windowed, FullScreen, Minimized, Hidden };
  Visibility mode = FullScreen;
  Visibility visibility() const { return mode; }
};

struct PositionMonitor
{
  struct { bool isValid() const { return true; } qint64 elapsed() const { return 0; } } m_elapsed;
  struct { bool Quiet(qint64) const { return false; } } m_motion;
  double m_lat = 0, m_lon = 0, m_stamp = 0, m_accuracy = 0, m_lastGoodStamp = 0;
  bool Refines(double stamp, double accuracy, double previous, double previousAccuracy, double now) const;
  bool KeepCurrent(double lat, double lon, double stamp, double accuracy, double speed, double now) const;
  void Begin(qint64) { m_stamp = m_accuracy = m_lastGoodStamp = 0; }
  void End() { Begin(0); }
  void Compare(bool) {}
  void Accepted(QString const &, double lat, double lon, double stamp, double radius, double)
  {
    m_lat = lat;
    m_lon = lon;
    m_stamp = stamp;
    m_accuracy = radius;
    if (radius <= 100) m_lastGoodStamp = stamp;
  }
};

struct MapItem
{
  PositionMonitor monitor;
  PositionMonitor * m_monitor = &monitor;
  struct Indoor { void PreciseSatellite() {} } indoor;
  Indoor * m_indoor = &indoor;
  void UpdateIndoorSources() {}
  void OnMeasuredPosition(location::GpsInfo const & info, QString const & source);
  bool m_contextFactory = false;
  Framework m_framework;
  Routing route;
  Routing * m_routing = &route;
  bool m_inBackground = false;
  bool m_transitGuiding = false;
  bool m_locationActive = false;
  bool m_liveLocation = false;
  bool m_preciseLocation = false;
  bool m_locationLost = true;
  qint64 m_locateDeadlineMs = 0;
  bool m_previewCentered = false;
  bool m_locationErrorShown = false;
  bool m_keepMapLocation = false;
  static constexpr int kLocationRetryMs = 60000;
  int m_locationRetryDelayMs = kLocationRetryMs;
  bool m_locationUnavailable = false;
  double m_lastLocationStamp = 0;
  double m_lastProviderStamp = 0;
  location::EMyPositionMode m_myPositionMode = location::NotFollowNoPosition;
  Timer m_locationRetry;
  Timer m_locationExpiry;
  Timer m_locationGrace;
  Timer m_approximateExpiry;
  Timer m_planningRequest;
  unsigned connections = 0;
  SailfishLocationService locationService{connections};
  SailfishLocationService * m_locationService = &locationService;
  Compass compass;
  Compass * m_compass = &compass;
  QVariantMap m_transitPosition;
  QVariantMap m_planningPosition;
  std::optional<location::GpsInfo> m_journeyEstimate;
  std::optional<location::GpsInfo> m_approximateLocation;
  std::optional<location::GpsInfo> m_coarsePreview;
  QString m_approximatePositionLabel;
  QVariantMap m_positionInfo;
  unsigned liveFixes = 0;
  location::GpsInfo lastFix;
  QWindow mapWindow;
  QWindow * window() { return &mapWindow; }
  bool simulatingLocation() const { return false; }
  void transitPositionChanged() {}
  void locationLostChanged() {}
  void locationUnavailableChanged() {}
  void positionInfoChanged() {}
  void myPositionModeChanged() {}
  void notice(QString const &) {}
  QVariantMap planningPosition() const;
  QVariantMap routePlanningPosition() const;
  bool GuidancePositionReady() const;
  void switchMyPositionMode();
  void OnMyPositionModeChanged(location::EMyPositionMode mode);
  void UpdateLocationService();
  void OnApplicationStateChanged(Qt::ApplicationState state);
  void UpdatePositionInfo() {}
  void ReconnectLocation();
  void InvalidateLocation();
  void SetLocationUnavailable(bool unavailable);
  void ShowApproximateLocation(location::GpsInfo const & info, double now);
  location::GpsInfo const * ApproximateLocation() const;
  void RefreshApproximateLocation();
  void approximatePositionLabelChanged() {}
  void ClearApproximateLocation();
  void UpdateApproximatePositionPixel() {}
  void CenterOnApproximateLocation();
  void OnLocationError(location::TLocationError errorCode);
  void OnLocationUpdated(location::GpsInfo const & info);
  void UpdateLocation(location::GpsInfo const & info)
  {
    ++liveFixes;
    lastFix = info;
    m_transitPosition["received"] = info.m_timestamp * 1000;
    m_transitPosition["accuracy"] = info.m_horizontalAccuracy;
    m_locationLost = false;
    m_framework.fixed = true;
  }
};

@PRODUCTION_METHODS@

int main()
{
  // A repeated pre-launch position must not stop the native acquisition timer.
  assert(!positioning::NewReceiverFix(9000, 9, 10020, 12000));
  assert(!positioning::NewReceiverFix(10000, 9, 10020, 12000));
  assert(!positioning::NewReceiverFix(11000, 241, 10020, 12000));
  assert(!positioning::NewReceiverFix(13000, 9, 10020, 12000));
  assert(!positioning::NewReceiverFix(11000, 9, 10020, 31000));
  assert(positioning::NewReceiverFix(11000, 9, 10020, 12000));
  assert(positioning::NeedsReceiverStart(0) && positioning::NeedsReceiverStart(1));
  assert(!positioning::NeedsReceiverStart(-1) && !positioning::NeedsReceiverStart(2) &&
         !positioning::NeedsReceiverStart(3));
  Routing routing;
  assert(routing.SelectVoice(true).language == "en" && routing.SelectVoice(true).neural);
  routing.external.language = "pt";
  assert(routing.SelectVoice(true).language == "pt" && !routing.SelectVoice(true).neural);
  routing.packs.portuguese = true;
  assert(routing.SelectVoice(true).neural);
  routing.preferNatural = false;
  assert(!routing.SelectVoice(true).neural);
  routing.external.language.clear();
  assert(routing.SelectVoice(true).language == "pt");
  routing.neural.portuguese = false;
  assert(routing.SelectVoice(true).language == "en");
  routing.preferred = "fa";
  routing.packs.nonRoad = true;
  assert(routing.SelectVoice(false).language == "fa" && routing.SelectVoice(true).language == "en");
  routing.neural.english = false;
  assert(routing.SelectVoice(true).language.isEmpty());

  settings::savedAt = 90;
  routing.SaveRouteForRestart();
  assert(settings::savedAt == 90);
  routing.m_framework.manager.points = 2;
  routing.m_navigating = true;
  routing.SaveRouteForRestart();
  assert(settings::savedAt == 100 && routing.m_framework.manager.saved == 1);
  routing.m_navigating = false;

  routing.m_resumeDriving = true;
  assert(!routing.ResumeDrivingAtPosition() && routing.m_resumeDriving && !routing.builds);
  routing.m_framework.fixed = true;
  assert(routing.ResumeDrivingAtPosition() && routing.m_startWhenBuilt && routing.builds == 1);
  assert(!routing.ResumeDrivingAtPosition() && routing.builds == 1);
  routing.m_resumeDriving = true;
  routing.m_startWhenBuilt = false;
  routing.m_drivingRecoveryDeadline = 99;
  assert(routing.ResumeDrivingAtPosition() && routing.previews == 1 && !routing.m_startWhenBuilt);

  routing.m_drivingStepEnds = {125, 600, 825};
  auto & travelled = routing.m_framework.manager.polyline.travelled;
  travelled = 145;
  routing.UpdateDrivingProgress();
  assert(routing.m_nextDrivingStep == 1 && routing.m_navigation["distanceToDrivingStep"] == "455.000000");
  travelled = 825;
  routing.UpdateDrivingProgress();
  assert(routing.m_nextDrivingStep == 2 && routing.m_navigation["distanceToDrivingStep"] == "0.000000");

  MapItem guidance;
  guidance.m_contextFactory = true;
  guidance.route.m_navigating = true;
  guidance.UpdateLocationService();
  guidance.OnApplicationStateChanged(Qt::ApplicationInactive);
  assert(guidance.m_framework.rendering && guidance.m_locationActive && !guidance.m_inBackground);
  assert(guidance.m_framework.backgroundTransitions == 0 && guidance.connections == 1);
  guidance.mapWindow.mode = QWindow::Minimized;
  guidance.OnApplicationStateChanged(Qt::ApplicationInactive);
  guidance.OnApplicationStateChanged(Qt::ApplicationHidden);
  assert(!guidance.m_framework.rendering && guidance.m_locationActive && guidance.route.navigating());
  assert(guidance.m_framework.backgroundTransitions == 1 && guidance.connections == 1);
  guidance.mapWindow.mode = QWindow::FullScreen;
  guidance.OnApplicationStateChanged(Qt::ApplicationActive);
  assert(guidance.m_framework.rendering && guidance.route.navigating() && guidance.connections == 1);
  assert(guidance.m_framework.foregroundTransitions == 1);
  guidance.route.m_navigating = false;
  guidance.OnApplicationStateChanged(Qt::ApplicationSuspended);
  assert(!guidance.m_locationActive && guidance.m_framework.backgroundTransitions == 2);

  MapItem map;
  map.m_myPositionMode = location::NotFollow;
  map.UpdateLocationService();
  assert(!map.m_locationActive && !map.m_locationRetry.isActive());
  map.m_contextFactory = true;
  map.UpdateLocationService();
  assert(map.m_locationActive && map.connections == 1 && map.m_locationService->IsActive());
  assert(map.m_locationService->interval == kGuidanceIntervalMs);
  map.OnLocationError(location::EGPSIsOff);
  assert(map.m_locationUnavailable && map.m_locationRetry.remainingTime() == kLocationErrorRetryMs);
  map.ReconnectLocation();
  assert(map.connections == 2 && map.m_locationRetry.remainingTime() == 16000);
  map.OnLocationError(location::EUnknown);
  assert(map.m_locationRetry.remainingTime() == 16000);

  location::GpsInfo sample;
  sample.m_timestamp = -300;
  sample.m_horizontalAccuracy = 10;
  map.OnLocationUpdated(sample);
  sample.m_timestamp = 110;
  map.OnLocationUpdated(sample);
  sample.m_timestamp = 96;
  sample.m_latitude = std::numeric_limits<double>::quiet_NaN();
  map.OnLocationUpdated(sample);
  sample.m_latitude = 0;
  sample.m_horizontalAccuracy = 0;
  map.OnLocationUpdated(sample);
  assert(map.m_locationLost && map.liveFixes == 0 && map.m_lastLocationStamp == 0);
  assert(map.ApproximateLocation() && map.ApproximateLocation()->m_horizontalAccuracy == 0);

  sample.m_timestamp = 98;
  sample.m_horizontalAccuracy = 800;
  map.OnLocationUpdated(sample);
  assert(map.m_locationLost && map.m_planningPosition.value("accuracy").toDouble() == 800);
  assert(!map.m_locationUnavailable && map.m_locationRetry.remainingTime() == MapItem::kLocationRetryMs);
  sample.m_timestamp = 97;
  sample.m_horizontalAccuracy = 15;
  sample.m_speed = std::numeric_limits<double>::infinity();
  map.OnLocationUpdated(sample);
  assert(!map.m_locationLost && map.liveFixes == 1 && map.lastFix.m_speed == -1);
  assert(!map.ApproximateLocation() && !map.m_approximateExpiry.isActive());
  assert(map.m_locationExpiry.remainingTime() == 27000);
  map.OnLocationUpdated(sample);
  sample.m_timestamp = 96.9;
  map.OnLocationUpdated(sample);
  assert(map.liveFixes == 1);
  sample.m_timestamp = 98.5;
  sample.m_horizontalAccuracy = 250;
  map.OnLocationUpdated(sample);
  assert(map.liveFixes == 1 && map.m_locationExpiry.remainingTime() == 27000);
  map.OnLocationError(location::ETimeout);
  assert(!map.m_locationLost && map.m_framework.fixed);
  map.InvalidateLocation();
  map.OnMyPositionModeChanged(location::NotFollowNoPosition);
  assert(map.m_locationLost && !map.m_framework.fixed && map.m_locationActive);
  assert(settings::lastLocationMode == location::PendingPosition);

  map.m_inBackground = true;
  map.UpdateLocationService();
  map.ReconnectLocation();
  assert(!map.m_locationActive && map.connections == 2);
  map.m_framework.recording = true;
  map.UpdateLocationService();
  assert(map.m_locationActive && map.connections == 3);
  assert(map.m_locationService->interval == kGuidanceIntervalMs);
  map.m_framework.recording = false;
  map.route.m_navigating = true;
  map.UpdateLocationService();
  map.ReconnectLocation();
  assert(map.m_locationActive && map.connections == 4);
  map.route.m_navigating = false;
  map.m_inBackground = false;
  map.route.m_resumeDriving = true;
  map.m_keepMapLocation = false;
  map.UpdateLocationService();
  map.OnLocationError(location::EDenied);
  assert(map.m_locationUnavailable);
  map.ReconnectLocation();
  assert(map.connections == 5 && map.m_locationRetry.isActive());
  sample.m_timestamp = 99;
  sample.m_horizontalAccuracy = 450;
  map.OnLocationUpdated(sample);
  assert(map.m_locationLost && map.liveFixes == 1 && map.m_locationRetry.remainingTime() == MapItem::kLocationRetryMs);
  sample.m_horizontalAccuracy = 80;
  map.OnLocationUpdated(sample);
  assert(map.liveFixes == 2 && !map.m_locationLost && map.m_locationExpiry.remainingTime() == 19000);
  map.InvalidateLocation();
  assert(map.m_locationRetry.remainingTime() == kGuidanceReconnectMs);
  map.route.m_resumeDriving = false;
  map.m_keepMapLocation = false;
  map.UpdateLocationService();
  assert(!map.m_locationActive && !map.m_locationRetry.isActive());

  map.m_planningRequest.start(20000);
  map.UpdateLocationService();
  assert(map.m_locationActive && !map.m_liveLocation && map.connections == 6);
  sample.m_timestamp = 99.5;
  map.OnLocationUpdated(sample);
  assert(map.liveFixes == 2 && map.m_planningPosition.value("received").toDouble() == 99500);
  assert(map.m_planningRequest.remainingTime() == 1000);
  map.route.m_resumeDriving = true;
  map.UpdateLocationService();
  assert(!map.m_planningRequest.isActive() && map.connections == 6);
  assert(map.m_locationService->interval == kGuidanceIntervalMs);
  map.OnLocationUpdated(sample);
  assert(map.liveFixes == 3 && !map.m_locationLost);

  MapItem acquisition;
  acquisition.m_contextFactory = true;
  acquisition.OnMyPositionModeChanged(location::PendingPosition);
  acquisition.OnMyPositionModeChanged(location::NotFollowNoPosition);
  assert(acquisition.m_keepMapLocation && acquisition.m_locationActive && acquisition.connections == 1);
  acquisition.switchMyPositionMode();
  assert(acquisition.m_locationActive && acquisition.m_framework.modeSwitches == 0);
  sample.m_horizontalAccuracy = 0;
  sample.m_timestamp = 60;
  acquisition.OnLocationUpdated(sample);
  assert(!acquisition.ApproximateLocation() && acquisition.m_framework.approximateCenters == 0);
  sample.m_timestamp = 99;
  acquisition.OnLocationUpdated(sample);
  assert(acquisition.m_framework.approximateCenters == 1 && acquisition.liveFixes == 0 && acquisition.m_locationLost);
  assert(acquisition.ApproximateLocation() && acquisition.m_approximateExpiry.remainingTime() == 29000);
  sample.m_horizontalAccuracy = 450;
  acquisition.OnLocationUpdated(sample);
  assert(acquisition.ApproximateLocation()->m_horizontalAccuracy == 450);
  sample.m_horizontalAccuracy = 0;
  acquisition.OnLocationUpdated(sample);
  assert(acquisition.ApproximateLocation()->m_horizontalAccuracy == 450);
  assert(acquisition.connections == 1 && acquisition.m_locationService->satellites);
  assert(acquisition.m_locationRetry.remainingTime() == MapItem::kLocationRetryMs);
  assert(acquisition.m_locationService->satellites);
  acquisition.switchMyPositionMode();
  assert(acquisition.connections == 1 && acquisition.m_framework.modeSwitches == 0);
  sample.m_horizontalAccuracy = 80;
  acquisition.OnLocationUpdated(sample);
  assert(acquisition.liveFixes == 1 && !acquisition.m_locationLost);
  assert(!acquisition.ApproximateLocation());
  sample.m_horizontalAccuracy = 12;
  acquisition.OnLocationUpdated(sample);
  assert(acquisition.liveFixes == 2 && acquisition.lastFix.m_horizontalAccuracy == 12);

  MapItem unopened;
  unopened.switchMyPositionMode();
  assert(unopened.m_keepMapLocation && unopened.m_locateDeadlineMs > QDateTime::now);
  assert(!unopened.m_locationActive);
  unopened.m_contextFactory = true;
  unopened.UpdateLocationService();
  assert(unopened.m_locationActive && unopened.m_locationService->satellites);
  assert(unopened.m_locationRetry.remainingTime() == kLocationInitialRetryMs);

  MapItem disabled;
  disabled.m_contextFactory = true;
  disabled.switchMyPositionMode();
  disabled.switchMyPositionMode();
  assert(disabled.m_framework.modeSwitches == 0 && disabled.m_framework.pendingRequests == 2);
  assert(disabled.connections == 1 && disabled.m_locationActive);

  MapItem warm;
  warm.m_contextFactory = true;
  warm.OnMyPositionModeChanged(location::PendingPosition);
  warm.OnApplicationStateChanged(Qt::ApplicationHidden);
  assert(warm.m_locationActive && warm.m_locationGrace.remainingTime() == kBackgroundLocationGraceMs);
  warm.OnApplicationStateChanged(Qt::ApplicationActive);
  assert(warm.m_locationActive && warm.connections == 1 && !warm.m_locationGrace.isActive());
  warm.OnApplicationStateChanged(Qt::ApplicationHidden);
  warm.m_locationGrace.stop();
  warm.UpdateLocationService();
  assert(!warm.m_locationActive);
  warm.OnApplicationStateChanged(Qt::ApplicationActive);
  assert(warm.connections == 2);

  // A measured fix can take over 30 seconds. An explicit locate request must still be honoured.
  warm.switchMyPositionMode();
  QDateTime::now += 33000;
  sample.m_timestamp = 132;
  sample.m_horizontalAccuracy = 15;
  warm.OnLocationUpdated(sample);
  assert(warm.liveFixes == 1 && warm.m_framework.measuredCenters == 1);

  // The trace has a useful cached fix followed by fresh, much wider network fixes.
  QDateTime::now = 200000;
  MapItem preview;
  preview.m_contextFactory = true;
  preview.OnMyPositionModeChanged(location::PendingPosition);
  sample.m_timestamp = 84;
  sample.m_horizontalAccuracy = 241;
  preview.OnLocationUpdated(sample);
  assert(preview.ApproximateLocation()->m_horizontalAccuracy == 241);
  preview.OnLocationError(location::ENotSupported);
  assert(preview.ApproximateLocation() && !preview.m_locationUnavailable);
  assert(preview.m_approximatePositionLabel.find("cmf_location_last_known_label") == 0);
  assert(preview.m_locationLost && preview.m_planningPosition.isEmpty() && preview.liveFixes == 0);
  assert(preview.routePlanningPosition().value("planningOnly").toBool());
  assert(!preview.GuidancePositionReady() && preview.route.planningFixes == 1);
  assert(preview.m_approximatePositionLabel == "cmf_location_last_known_label");
  preview.switchMyPositionMode();
  assert(preview.m_framework.approximateCenters == 1);

  sample.m_timestamp = 199;
  sample.m_horizontalAccuracy = 9000;
  preview.OnLocationUpdated(sample);
  assert(preview.ApproximateLocation()->m_horizontalAccuracy == 241);
  assert(preview.m_planningPosition.isEmpty() && preview.liveFixes == 0);
  QDateTime::now = 384000;
  sample.m_timestamp = 383;
  preview.OnLocationUpdated(sample);
  assert(preview.ApproximateLocation()->m_horizontalAccuracy == 9000);
  assert(preview.routePlanningPosition().isEmpty());
  assert(preview.m_approximatePositionLabel == "cmf_location_approximate_label");
  assert(preview.m_locationLost && preview.m_planningPosition.isEmpty() && preview.liveFixes == 0);
  QDateTime::now = 413000;
  preview.RefreshApproximateLocation();
  assert(!preview.ApproximateLocation() && preview.m_approximatePositionLabel.isEmpty());

  sample.m_timestamp = 412;
  sample.m_horizontalAccuracy = 241;
  preview.OnLocationUpdated(sample);
  assert(!preview.m_locationLost && preview.liveFixes == 1 && preview.GuidancePositionReady());
  assert(preview.lastFix.m_horizontalAccuracy == 241 && preview.lastFix.m_speed < 0);
  sample.m_timestamp = 411;
  sample.m_horizontalAccuracy = 15;
  preview.OnLocationUpdated(sample);
  assert(preview.liveFixes == 2 && preview.lastFix.m_horizontalAccuracy == 15);
  sample.m_timestamp = 413;
  sample.m_horizontalAccuracy = 241;
  preview.OnLocationUpdated(sample);
  assert(preview.liveFixes == 2 && preview.lastFix.m_horizontalAccuracy == 15);
  QDateTime::now = 442000;
  preview.InvalidateLocation();
  assert(!preview.GuidancePositionReady() && preview.routePlanningPosition().value("planningOnly").toBool());
  preview.switchMyPositionMode();
  sample.m_timestamp = 441;
  sample.m_horizontalAccuracy = 15;
  preview.OnLocationUpdated(sample);
  assert(!preview.ApproximateLocation() && preview.liveFixes == 3 && preview.m_framework.measuredCenters >= 1);

  MapItem draft;
  draft.m_contextFactory = true;
  draft.route.m_framework.manager.points = 2;
  draft.UpdateLocationService();
  assert(draft.m_locationActive && draft.m_liveLocation && draft.m_preciseLocation);
  sample.m_horizontalAccuracy = 241;
  draft.OnLocationUpdated(sample);
  assert(draft.GuidancePositionReady() && draft.routePlanningPosition().value("accuracy").toDouble() == 241);
  draft.OnLocationError(location::EDenied);
  assert(!draft.GuidancePositionReady() && draft.routePlanningPosition().isEmpty());
  assert(!draft.m_journeyEstimate);

  // An accurate network response arrives after a newer coarse position.
  // Its original timestamp controls expiry, including the wait for HTTP.
  MapItem delayed;
  delayed.m_contextFactory = true;
  delayed.route.m_framework.manager.points = 2;
  delayed.UpdateLocationService();
  QDateTime::now = 450000;
  sample.m_timestamp = 449;
  sample.m_horizontalAccuracy = 241;
  delayed.OnMeasuredPosition(sample, "Network");
  sample.m_timestamp = 444;
  sample.m_horizontalAccuracy = 24;
  delayed.OnMeasuredPosition(sample, "HERE API");
  assert(delayed.liveFixes == 2 && delayed.lastFix.m_horizontalAccuracy == 24);
  assert(delayed.m_lastLocationStamp == 444000 && delayed.m_locationExpiry.remaining == 14000);
  sample.m_timestamp = 443;
  sample.m_horizontalAccuracy = 9;
  delayed.OnMeasuredPosition(sample, "GNSS");
  assert(delayed.liveFixes == 2);
  // Replay all 23 Mlsdb readings from the indoor trial with a fixed source clock.
  MapItem indoor;
  indoor.m_contextFactory = true;
  indoor.route.m_framework.manager.points = 2;
  indoor.UpdateLocationService();
  sample.m_timestamp = 500;
  sample.m_horizontalAccuracy = 241;
  for (int ageMs = 48200; ageMs <= 70200; ageMs += 1000)
  {
    QDateTime::now = 500000 + ageMs;
    indoor.OnLocationUpdated(sample);
    auto const origin = indoor.routePlanningPosition();
    assert(indoor.liveFixes == 0 && !indoor.GuidancePositionReady());
    assert(origin.value("planningOnly").toBool() && origin.value("received").toDouble() == 500000);
    assert(positioning::CanStartFromEstimate(origin.value("received").toDouble(),
                                             origin.value("accuracy").toDouble(), QDateTime::now));
  }
  sample.m_timestamp = 570;
  sample.m_horizontalAccuracy = 900;
  indoor.OnLocationUpdated(sample);
  assert(indoor.ApproximateLocation()->m_horizontalAccuracy == 241);
  assert(indoor.routePlanningPosition().value("received").toDouble() == 500000);
  sample.m_timestamp = 500;
  sample.m_horizontalAccuracy = 241;
  QDateTime::now = 870000;
  indoor.OnLocationUpdated(sample);
  assert(indoor.routePlanningPosition().isEmpty() && indoor.liveFixes == 0);
  assert(!positioning::CanStartFromEstimate(500000, 241, 800000));
  assert(!positioning::CanStartFromEstimate(870001, 241, QDateTime::now));
  assert(!positioning::CanStartFromEstimate(799000, 351, QDateTime::now));
  assert(!positioning::CanStartFromEstimate(799000, 0, QDateTime::now));
  indoor.route.m_navigating = true;
  sample.m_timestamp = 870;
  sample.m_horizontalAccuracy = 8;
  indoor.OnLocationUpdated(sample);
  assert(indoor.liveFixes == 1 && indoor.GuidancePositionReady());
  QDateTime::now += 20000;
  indoor.InvalidateLocation();
  assert(!indoor.GuidancePositionReady() && indoor.route.suspended == 1);
  assert(indoor.ApproximateLocation() && indoor.ApproximateLocation()->m_timestamp == 870);
  indoor.OnLocationError(location::EDenied);
  assert(!indoor.ApproximateLocation() && !indoor.m_journeyEstimate);
}
