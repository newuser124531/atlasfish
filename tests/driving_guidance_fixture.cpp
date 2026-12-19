#include <algorithm>
#include <cassert>
#include <cstdint>
#include <map>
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
  bool IsRouteValid() const { return true; }
  Polyline const & GetRoutePolyline() const { return polyline; }
};

struct Framework
{
  bool fixed = false;
  Manager manager;
  bool GetCurrentPosition() const { return fixed; }
  Manager const & GetRoutingManager() const { return manager; }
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

struct Routing
{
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
  unsigned builds = 0;
  unsigned previews = 0;
  Framework m_framework;
  std::vector<double> m_drivingStepEnds;
  int m_nextDrivingStep = -1;
  std::map<std::string, std::string> m_navigation;
  QString wantedVoiceLanguage() const { return preferred; }
  bool preferNaturalVoice() const { return preferNatural; }
  void SetDrivingRecoveryPending(bool pending) { m_resumeDriving = pending; }
  void setStartToMyPosition() { assert(m_framework.fixed); ++builds; }
  void OnPointsChanged() { ++previews; }
  VoiceSelection SelectVoice(bool road) const;
  bool ResumeDrivingAtPosition();
  void UpdateDrivingProgress();
};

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
}
