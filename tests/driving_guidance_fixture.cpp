#include <algorithm>
#include <cassert>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct QString : std::string
{
  using std::string::string;
  bool isEmpty() const { return empty(); }
  std::string toStdString() const { return *this; }
};

#define QStringLiteral(text) QString(text)
#define LOG(level, arguments) do {} while (false)

struct QDateTime { static int64_t currentMSecsSinceEpoch() { return 100000; } };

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
  Manager manager;
  bool GetCurrentPosition() const { return fixed; }
  bool IsTrackRecordingEnabled() const { return false; }
  void OnLocationError(int) {}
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
void Set(char const *, int64_t value) { savedAt = value; }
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
enum EMyPositionMode { NotFollowNoPosition };
}

struct Timer
{
  int remaining = -1;
  bool isActive() const { return remaining >= 0; }
  int remainingTime() const { return remaining; }
  void start(int timeout) { remaining = timeout; }
  void stop() { remaining = -1; }
};

struct LocationService
{
  int starts = 0;
  void Start() { ++starts; }
  void Stop() {}
};

struct Compass
{
  void start() {}
  void stop() {}
};

constexpr int kDrivingLocationRetryMs = 45000;
constexpr int kDrivingLocationErrorRetryMs = 5000;
#define emit

QString Localized(char const * text) { return text; }

struct MapItem
{
  bool m_contextFactory = false;
  Framework m_framework;
  Routing route;
  Routing * m_routing = &route;
  bool m_inBackground = false;
  bool m_transitGuiding = false;
  bool m_locationActive = false;
  bool m_drivingLocationRetried = false;
  bool m_locationLost = false;
  bool m_locationErrorShown = false;
  location::EMyPositionMode m_myPositionMode = location::NotFollowNoPosition;
  Timer m_drivingLocationRetry;
  std::unique_ptr<LocationService> m_locationService = std::make_unique<LocationService>();
  Compass compass;
  Compass * m_compass = &compass;
  std::string m_transitPosition;
  std::string m_planningPosition;
  unsigned reconnects = 0;
  bool simulatingLocation() const { return false; }
  void transitPositionChanged() {}
  void locationLostChanged() {}
  void notice(QString const &) {}
  void UpdateLocationService(bool restart = false);
  void RetryDrivingLocation();
  void OnLocationError(location::TLocationError errorCode);
};

std::unique_ptr<LocationService> CreateDesktopLocationService(MapItem & item)
{
  ++item.reconnects;
  return std::make_unique<LocationService>();
}

@PRODUCTION_METHODS@

int main()
{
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

  MapItem map;
  map.route.m_resumeDriving = true;
  map.UpdateLocationService();
  assert(!map.m_locationActive && !map.m_drivingLocationRetry.isActive());
  map.m_contextFactory = true;
  map.UpdateLocationService();
  assert(map.m_locationActive && map.m_locationService->starts == 1);
  assert(map.m_drivingLocationRetry.remainingTime() == kDrivingLocationRetryMs);
  map.OnLocationError(location::EGPSIsOff);
  assert(map.m_drivingLocationRetry.remainingTime() == kDrivingLocationErrorRetryMs);
  map.m_drivingLocationRetry.remaining = 1000;
  map.OnLocationError(location::EUnknown);
  assert(map.m_drivingLocationRetry.remainingTime() == 1000);
  map.m_drivingLocationRetry.stop();
  map.RetryDrivingLocation();
  assert(map.reconnects == 1 && map.m_locationService->starts == 1);
  map.RetryDrivingLocation();
  assert(map.reconnects == 1);
  assert(!map.m_drivingLocationRetry.isActive());
  map.m_inBackground = true;
  map.UpdateLocationService();
  map.RetryDrivingLocation();
  assert(!map.m_locationActive && map.reconnects == 1);
  map.m_inBackground = false;
  map.UpdateLocationService();
  map.OnLocationError(location::EDenied);
  map.UpdateLocationService();
  assert(!map.m_drivingLocationRetry.isActive());
  map.route.m_resumeDriving = false;
  map.UpdateLocationService();
  map.RetryDrivingLocation();
  assert(map.reconnects == 1 && !map.m_drivingLocationRetry.isActive());
}
