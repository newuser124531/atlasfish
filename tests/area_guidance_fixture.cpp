#include "sailfish/area_guidance.hpp"
#include <QStringList>
#include <QVariantMap>
#include <cassert>
#include <string>

namespace sailfish
{
struct Clock
{
  static inline double now = 548200.0;
  static double currentMSecsSinceEpoch() { return now; }
};
#define QDateTime Clock
struct Point { double x, y; };
namespace mercator
{
struct Bounds { static constexpr double kMetersInDegree = 1; };
Point FromLatLon(double lat, double lon) { return {lon, lat}; }
}
namespace platform
{
struct Distance
{
  double metres;
  static Distance CreateFormatted(double m) { return {m}; }
  std::string ToString() const { return std::to_string(int(metres)) + " m"; }
};
}
QString ToQString(std::string const & s) { return QString::fromStdString(s); }
QString Localized(char const * key) { return QString::fromLatin1(key); }
struct Route
{
  std::vector<Point> points{{0,0},{1000,0},{2200,0},{3600,0}};
  std::vector<double> ends{1000,2200,3600};
  bool IsValid() const { return true; }
  bool IsRouteValid() const { return true; }
  Route const & GetPolyline() const { return *this; }
  Route const & GetRoutePolyline() const { return *this; }
  Route const & GetRoutingManager() const { return *this; }
  auto const & GetPoints() const { return points; }
  auto const & GetSegDistanceMeters() const { return ends; }
  struct Step { std::string m_textualInstruction; };
  std::vector<Step> GetRouteTurnsForDisplay(std::string const &) const
  {
    return {{"Direita"}, {"Esquerda"}, {"Chegou"}};
  }
};
struct Routing
{
  enum { Vehicle, Pedestrian, Bicycle };
  Route m_framework;
  std::vector<double> m_drivingStepEnds{1000,2200,3600};
  QVariantList m_drivingSteps{
      QVariantMap{{"instruction", "Right"}}, QVariantMap{{"instruction", "Left"}},
      QVariantMap{{"instruction", "You have arrived"}, {"destination", true}}};
  QVariantMap m_navigation{{"planned", true}};
  QVariantMap fix{{"lat",0.0},{"lon",0.0},{"received",500000.0},{"accuracy",241.0},{"planningOnly",true}};
  int m_nextDrivingStep = 0;
  bool m_startedFromArea = true, m_navigating = true, m_building = false, m_aligning = false;
  bool enabled = true, ready = false;
  QString m_stepLocale = "en", language = "en", m_spokenStepLocale;
  QStringList m_spokenSteps, m_lastGuidance, heard;
  area::Tracker m_areaTracker;
  QString voiceLanguage() const { return language; }
  bool voiceEnabled() const { return enabled; }
  bool roadVoiceAvailable() const { return true; }
  QString voiceText(QString const & key, QStringList const &) const { return key; }
  void SpeakGuidance(QStringList const & words) { heard.append(words); }
  void cancelGuidance() { m_lastGuidance.clear(); }
  void navigationChanged() {}
  QVariantMap m_routeOrigin() const { return fix; }
  bool m_guidancePositionReady() const { return ready; }
  bool HasStreetPosition() const { return false; }
  int routerType() const { return Vehicle; }
  void sample(double x, double time)
  {
    ready = true;
    Clock::now = time;
    fix["lon"] = x;
    fix["received"] = time;
    fix["planningOnly"] = false;
    UpdateAreaGuidance();
  }
  int AreaStep() const;
  void UpdateAreaGuidance();
  void SpeakAreaStep(int, bool);
  void reviewTurn(int);
  void repeatGuidance();
  void SuspendGuidance();
};

@PRODUCTION@
}  // namespace sailfish

int main()
{
  using namespace sailfish;
  Routing r;
  for (int i = 0; i != 23; ++i)
  {
    Clock::now = 548200 + 1000 * i;
    r.UpdateAreaGuidance();
  }
  assert(r.heard.size() == 1 && r.heard.first() == "cmf_driving_overview. Right");
  assert(r.AreaStep() == 0 && !r.m_navigation.contains("areaDistance"));
  r.reviewTurn(1);
  assert(r.heard.last().endsWith("Left") && r.AreaStep() == 0 && r.m_nextDrivingStep == 0);
  r.repeatGuidance();
  assert(r.heard.size() == 3 && r.heard.last().endsWith("Left"));
  r.reviewTurn(-1);
  r.reviewTurn(3);
  assert(r.heard.size() == 3);
  r.enabled = false;
  r.reviewTurn(2);
  r.repeatGuidance();
  assert(r.heard.size() == 3);
  r.enabled = true;
  r.language = "pt";
  r.reviewTurn(0);
  assert(r.heard.last().endsWith("Direita"));
  r.language = "en";

  r.sample(600, 580000);
  assert(r.m_navigation.contains("areaDistance"));
  assert(r.m_navigation.value("areaRemaining").toString().endsWith("3000 m"));
  r.sample(1010, 591000);  // the circle spans a turn
  assert(!r.m_navigation.contains("areaDistance") && !r.m_navigation.contains("areaRemaining") && r.AreaStep() == 0);
  r.sample(1400, 605000);
  r.sample(1450, 605000);  // same timestamp
  r.sample(1400, 606000);  // new timestamp without movement
  assert(r.AreaStep() == 0 && r.heard.size() == 4);
  r.sample(1470, 608000);
  assert(r.AreaStep() == 1 && r.heard.last() == "cmf_location_approximate_label. Left");
  assert(r.m_nextDrivingStep == 0 && r.m_navigation.contains("areaDistance"));
  r.sample(1510, 609000);
  assert(r.heard.size() == 5);
  r.SuspendGuidance();
  assert(!r.m_navigation.contains("areaDistance") && r.AreaStep() == 1);
  r.sample(2600, 650000);
  r.sample(2650, 652000);
  assert(r.AreaStep() == 2 && !r.heard.last().contains("arrived"));
  assert(r.heard.last().endsWith("cmf_to_placeholder"));
  r.m_aligning = true;
  r.reviewTurn(0);
  r.repeatGuidance();
  r.m_navigating = false;
  r.m_aligning = false;
  r.reviewTurn(0);
  assert(r.heard.size() == 6);

  Routing expired;
  Clock::now = 800000;
  expired.UpdateAreaGuidance();
  assert(expired.heard.isEmpty());
  auto const & route = r.m_framework;
  assert(!area::Locate(route.points, route.ends, route.ends, Point{500,500}, 1, 241));
  assert(!area::Locate(route.points, route.ends, route.ends, Point{1000,0}, 1, 241));
  assert(!area::Locate(route.points, route.ends, route.ends, Point{500,0}, 1, 351));
  std::vector<Point> loop{{0,0},{1000,0},{1000,100},{0,100}};
  std::vector<double> ends{1000,1100,2100};
  assert(!area::Locate(loop, ends, ends, Point{400,25}, 1, 241));
  area::Tracker t;
  assert(!t.Observe(area::Match{1,1100,1100}, 10000, 10000, 241, 0, 70));
  assert(!t.Observe(area::Match{1,1600,600}, 11000, 11000, 241, 0, 70));
  assert(!t.Observe(area::Match{1,1640,560}, 12000, 32000, 241, 0, 70));
  assert(!t.Observe(area::Match{1,1640,560}, 12000, 11000, 241, 0, 70));
  assert(!t.Observe(area::Match{0,500,500}, 13000, 13000, 241, 1, 70));
}
