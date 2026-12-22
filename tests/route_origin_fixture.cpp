// Local engine/Qt value fixtures. The changed production method bodies are inserted below.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "sailfish/location_policy.hpp"
#include "sailfish/area_guidance.hpp"
namespace positioning = sailfish::positioning;
#define emit
using std::size_t;

struct Position { double x=0, y=0; };
namespace m2 { using PointD = Position; }
namespace routing {
int GetLastUsedRouter() { return 0; }
struct FollowingInfo {};
struct RouterDelegate { static constexpr uint32_t kNoTimeout = 0; };
}
namespace settings { void Set(char const *, int64_t) {} }
constexpr char kDrivingRecoveryTime[] = "";
constexpr int kDrivingRecoveryWindowSeconds = 600;
template <class T> T LoadSetting(char const *, T fallback) { return fallback; }
constexpr char kVoiceEnabledSetting[] = "";
struct QDateTime { static inline int64_t now = 100000; static int64_t currentMSecsSinceEpoch() { return now; } };
template <class T> struct QPointer {
  T * pointer;
  explicit QPointer(T * p) : pointer(p) {}
  explicit operator bool() const { return pointer != nullptr; }
  T * operator->() const { return pointer; }
};
enum class RouteMarkType { Start, Intermediate, Finish };
struct RouteMarkData {
  RouteMarkType m_pointType=RouteMarkType::Start;
  bool m_isMyPosition=false;
  Position m_position;
  size_t m_intermediateIndex=0;
  std::string m_title;
  std::string m_subTitle;
};
struct Text { std::string value; std::string toStdString() const { return value; } };
struct Value {
  double number=0; std::string text; bool numeric=false, boolean=false;
  Value()=default;
  Value(double n):number(n),numeric(true) {}
  Value(bool b):boolean(b) {}
  Value(char const *s):text(s) {}
  static Value flag(bool b) { Value v; v.boolean=b; return v; }
  double toDouble(bool *ok=nullptr) const { if(ok)*ok=numeric; return number; }
  bool toBool() const { return boolean; }
  Text toString() const { return {text}; }
};
struct QVariantMap {
  std::map<std::string,Value> values;
  QVariantMap()=default;
  bool isEmpty() const { return values.empty(); }
  QVariantMap(std::initializer_list<std::pair<std::string const,Value>> v):values(v) {}
  Value value(char const *key) const { auto p=values.find(key);return p==values.end()?Value{}:p->second; }
  Value operator[](char const *key) const { return value(key); }
  Value &operator[](char const *key) { return values[key]; }
  void remove(char const *key) { values.erase(key); }
  void clear() { values.clear(); }
};
struct InputPoint { QVariantMap value; QVariantMap toMap() const { return value; } };
struct QVariantList {
  std::vector<InputPoint> values;
  int size() const { return static_cast<int>(values.size()); }
  InputPoint operator[](int i) const { return values.at(static_cast<size_t>(i)); }
};
namespace mercator { Position FromLatLon(double lat,double lon) { return {lat,lon}; } }

namespace storage { struct CountriesSet {}; }
enum class RouterResultCode { NoCurrentPosition };
struct CoreRouteOrigin {
  struct Mark {
    std::optional<Position> point;
    bool HasPosition() const { return point.has_value(); }
    Position GetPivot() const { return *point; }
  };
  struct Bookmarks {
    Mark mark;
    Mark const & MyPositionMark() const { return mark; }
  } bookmarks;
  Bookmarks * m_bmManager = &bookmarks;
  bool noPosition = false;
  void CallRouteBuilded(RouterResultCode code, storage::CountriesSet)
  {
    assert(code == RouterResultCode::NoCurrentPosition);
    noPosition = true;
  }
  void Resolve(std::vector<RouteMarkData> & routePoints, std::optional<Position> const & planningPosition)
  {
@CORE_RESOLVE_MY_POSITION@
  }
};

struct Manager {
  std::vector<RouteMarkData> points;
  std::vector<RouteMarkData> savedPoints;
  std::vector<RouteMarkData> GetRoutePoints() const { return points; }
  size_t GetRoutePointsCount() const { return points.size(); }
  void AddRoutePoint(RouteMarkData &&point,bool) {
    points.erase(std::remove_if(points.begin(),points.end(),[&](RouteMarkData const &p) {
      return (point.m_pointType!=RouteMarkType::Intermediate && p.m_pointType==point.m_pointType) ||
             (point.m_isMyPosition && p.m_isMyPosition);
    }),points.end());
    points.push_back(std::move(point));
    std::stable_sort(points.begin(),points.end(),[](auto const &a,auto const &b) {
      return a.m_pointType<b.m_pointType;
    });
  }
  void RemoveRoutePoint(RouteMarkType type,size_t index) {
    points.erase(std::remove_if(points.begin(),points.end(),[&](auto const &p) {
      return p.m_pointType==type && (type!=RouteMarkType::Intermediate || p.m_intermediateIndex==index);
    }),points.end());
  }
  void MoveRoutePoint(size_t from,size_t to) {
    auto point=points.at(from);points.erase(points.begin()+from);points.insert(points.begin()+to,point);
    Retype();
  }
  void Retype() {
    for(size_t i=0;i<points.size();++i)
      points[i].m_pointType=i==0?RouteMarkType::Start:i+1==points.size()?RouteMarkType::Finish:RouteMarkType::Intermediate;
  }
  void GetRouteFollowingInfo(routing::FollowingInfo &) {}
  unsigned followed = 0;
  std::optional<Position> lastEstimate;
  void FollowRoute() { ++followed; }
  void SetRouter(int) {}
  void BuildRoute(uint32_t, std::optional<Position> origin) { lastEstimate = origin; }
  void CloseRouting(bool remove) { if(remove)points.clear(); }
  void DeleteSavedRoutePoints() {}
  bool HasSavedRoutePoints() const { return !savedPoints.empty(); }
  template<class Callback> void LoadRoutePoints(Callback callback) { points=savedPoints;callback(true); }
};
struct PlaceInfo {
  RouteMarkType type=RouteMarkType::Start;
  Position position{40,2};
  bool mine=false;
  std::string GetTitle() const { return "selected place"; }
  std::string GetSubtitle() const { return ""; }
  bool IsMyPosition() const { return mine; }
  Position GetMercator() const { return position; }
  bool IsRoutePoint() const { return true; }
  RouteMarkType GetRouteMarkType() const { return type; }
  size_t GetIntermediateIndex() const { return 0; }
};
struct Framework {
  Manager manager;
  std::optional<Position> current;
  PlaceInfo place;
  bool selected=true;
  Manager &GetRoutingManager() { return manager; }
  Manager const &GetRoutingManager() const { return manager; }
  std::optional<Position> GetCurrentPosition() const { return current; }
  bool HasPlacePageInfo() const { return selected; }
  PlaceInfo const &GetCurrentPlacePageInfo() const { return place; }
  void DeactivateMapSelection() { selected=false; }
};
struct Routing {
  enum { Vehicle, Pedestrian, Bicycle, Transit, Ruler };
  enum { Start=static_cast<int>(RouteMarkType::Start), Finish=static_cast<int>(RouteMarkType::Finish) };
  Framework m_framework;
  @DEFAULT_START_MEMBER@
  bool m_navigating=false,m_waitingForPosition=false,m_startWhenBuilt=false,m_building=false;
  bool m_waitingToStart=false,m_needsBetterOrigin=false,m_modeSelected=true,m_built=true,m_buildCancelled=false;
  bool guidanceReady=true, m_startedFromArea=false;
  int m_savedNextStop=-1, m_darkOutsideCheckMs=0;
  int64_t m_drivingRecoveryDeadline=0;
  QVariantMap estimate;
  QVariantMap m_routeOrigin() const { return estimate; }
  bool m_guidancePositionReady() const { return guidanceReady; }
  struct Timer { void start(int) {} void stop() {} } m_alternativeWatchdog;
  struct Voice { void Reset() {} void Refresh() {} } voice;
  Voice * m_voice=&voice, * m_neuralVoice=&voice;
  int mode=Vehicle,builds=0,pointSignals=0,m_journeyOptionsType=-1,m_resultGeneration=0;
  std::optional<bool> m_journeyOptimize;
  std::vector<std::string> m_lastGuidance;
  std::vector<int> endpointPrompts;
  int replacements=0;
  bool active() const { return !m_framework.manager.points.empty(); }
  int routerType() const { return mode; }
  void UseRouter(int type) { mode=type; m_modeSelected=true; }
  bool modeSelected() const { return m_modeSelected; }
  bool disclaimerAccepted() const { return true; }
  void SetDrivingRecoveryPending(bool) {}
  bool ResumeDrivingAtPosition() { return false; }
  void routerTypeChanged() {}
  void waitingToStartChanged() {}
  void ClearElevationActivePoint() {}
  void SaveRouteForRestart() {}
  void UpdateVoiceLocale() {}
  void UpdateNavigationStyle() {}
  void navigatingChanged() {}
  void navigationChanged() {}
  QVariantMap m_navigation;
  QVariantMap m_drivingSteps{{"first", true}};
  int m_nextDrivingStep = -1;
  unsigned cancelled = 0, live = 0;
  void cancelGuidance() { ++cancelled; m_lastGuidance.clear(); }
  void SuspendGuidance();
  void UpdateAreaGuidance() {}
  sailfish::area::Tracker m_areaTracker;
  void ShowPlannedNavigation();
  QVariantMap MakeNavigation(routing::FollowingInfo const &, double) {
    return {{"turnIcon", "straight"}, {"arrival", "12:00"}, {"speed", 30.0}, {"distanceToDrivingStep", "20 m"}};
  }
  void UpdateLiveNavigation(double speed) {
    ++live;
    m_navigation = MakeNavigation({}, speed);
    m_nextDrivingStep = 2;
    m_lastGuidance = {"Turn right"};
  }
  void UpdateNavigation(double);
  void UpdateDarkOutside() {}
  bool m_aligning = false;
  void FinishAreaStart();
  std::optional<m2::PointD> CurrentRouteOrigin() const;
  bool HasJourneyOrigin() const;
  bool HasStreetPosition() const;
  bool RefreshAreaStart();
  bool m_builtFromArea = false;
  void SetWaitingToStart(bool waiting);
  bool canStart() const;
  void start();
  void BuildCurrent(bool candidate);
  void OnPlanningPositionAvailable();
  bool journeyOptimization() const { return false; }
  void Build() { ++builds; }
  void pointsChanged() { ++pointSignals; }
  void optionsChanged() {}
  void stateChanged() {}
  void cancelPick() {}
  void ResetAlternatives() {}
  void ClearResult() { m_waitingForPosition=false; }
  void close() { CloseRoute();m_navigating=false; }
  void EndNavigation() { CloseRoute();m_navigating=false; }
  void StopGuidance() { m_lastGuidance.clear(); }
  void LeaveNavigation() { m_navigating=false; m_aligning=false; m_startedFromArea=false; }
  bool ReorderWaypoints(bool reverse) {
    auto &points=m_framework.manager.points;
    if(!reverse || m_navigating || points.size()<2)return false;
    std::reverse(points.begin(),points.end());m_framework.manager.Retype();return true;
  }
  bool EnsureDefaultStart();
  void routeFromPlace();
  void routeToPlace();
  bool TakePlacePoint(RouteMarkData &point);
  void routeReplacementRequested() { ++replacements;m_framework.manager.points.clear(); }
  void endpointRequested(int type) { endpointPrompts.push_back(type); }
  void OnPositionFound();
  void OnPointsChanged();
  void AddPoint(RouteMarkData &&point);
  void setRouterType(int type);
  void setStartToMyPosition();
  void removePoint(int index);
  void removePlacePoint();
  void movePoint(int from,int to);
  void reverseRoute();
  bool canReverse() const;
  void CloseRoute();
  void restoreSavedRoute();
  bool routeToSavedPlace(int type,QVariantMap const &point);
  void planRoute(int type,QVariantList const &points);
};

@REAL_ROUTING_METHODS@

RouteMarkData point(RouteMarkType type,double x=10,bool mine=false) {
  RouteMarkData p;p.m_pointType=type;p.m_position={x,20};p.m_isMyPosition=mine;return p;
}
void fix(Routing &r,double x=51) { r.m_framework.current=Position{x,-0.1}; }
void finish(Routing &r) { r.AddPoint(point(RouteMarkType::Finish)); }
void currentStart(Routing const &r,double x=51) {
  auto const &p=r.m_framework.manager.points;
  assert(p.size()>=2 && p.front().m_pointType==RouteMarkType::Start);
  assert(p.front().m_isMyPosition && p.front().m_position.x==x);
}
QVariantMap named(double lat,double lon) { return {{"lat",lat},{"lon",lon},{"name","chosen place"}}; }

int main() {
  {
    CoreRouteOrigin core;
    std::vector<RouteMarkData> points{point(RouteMarkType::Start, 0, true), point(RouteMarkType::Finish, 10)};
    core.Resolve(points, std::nullopt);
    assert(core.noPosition);
    core.noPosition = false;
    core.Resolve(points, Position{40, 2});
    assert(!core.noPosition && points.front().m_isMyPosition && points.front().m_position.x == 40);
    core.bookmarks.mark.point = Position{41, 2};
    core.Resolve(points, Position{40, 2});
    assert(points.front().m_position.x == 40 && points.back().m_position.x == 10);
    core.Resolve(points, std::nullopt);
    assert(points.front().m_position.x == 41);
  }
  // A first fix arriving before a queued error or render callback is sufficient.
  {
    Routing r;
    r.guidanceReady = false;
    finish(r);
    r.setStartToMyPosition();
    r.BuildCurrent(false);
    assert(r.m_waitingForPosition && !r.m_building && !r.m_framework.manager.lastEstimate);
    auto attempts = r.builds;
    r.estimate = {{"lat", 10.1}, {"lon", 3.1}, {"accuracy", 241.0}};
    r.guidanceReady = true;
    r.OnPositionFound();
    assert(r.builds == attempts + 1);
    r.BuildCurrent(false);
    assert(!r.m_waitingForPosition && !r.m_needsBetterOrigin);
    assert(r.m_framework.manager.lastEstimate->x == 10.1 && !r.m_framework.current);
    r.m_building = false;
    assert(r.HasJourneyOrigin() && !r.HasStreetPosition());
    r.start();
    assert(r.m_navigating && r.m_startedFromArea && r.m_framework.manager.followed == 0);
    assert(r.cancelled == 1 && r.live == 0 && r.m_navigation.value("planned").toBool());
    assert(!r.RefreshAreaStart());
    r.estimate = {{"lat", 10.2}, {"lon", 3.1}, {"accuracy", 9.0}};
    assert(r.HasStreetPosition() && r.CurrentRouteOrigin()->x == 10.2);
    assert(r.RefreshAreaStart() && r.m_aligning && r.m_building && !r.RefreshAreaStart());
    assert(r.m_framework.manager.lastEstimate->x == 10.2);
    assert(!r.m_builtFromArea && !r.m_needsBetterOrigin && r.m_navigating);
    r.UpdateNavigation(20);
    assert(r.live == 0);
    r.m_building = false;
    r.FinishAreaStart();
    r.FinishAreaStart();
    assert(r.m_navigating && !r.m_startedFromArea && !r.m_aligning && r.m_framework.manager.followed == 1);
    assert(r.live == 1);
    r.guidanceReady = false;
    r.estimate = {};
    fix(r);
    assert(!r.HasStreetPosition() && !r.CurrentRouteOrigin());
  }
  // Age and uncertainty are preserved on every repeat. A late route
  // result cannot resume an abandoned trip or follow with expired precision.
  for (int outcome = 0; outcome < 4; ++outcome) {
    Routing r;
    r.guidanceReady = false;
    r.estimate = {{"lat", 10.1}, {"lon", 3.1}, {"accuracy", 241.0}, {"received", 500000.0}};
    QDateTime::now = 548200;
    finish(r);
    r.setStartToMyPosition();
    r.BuildCurrent(false);
    r.m_building = false;
    r.start();
    for (int ms = 48200; ms <= 70200; ms += 1000) {
      QDateTime::now = 500000 + ms;
      r.UpdateNavigation(15);
      assert(r.m_navigating && r.m_startedFromArea && !r.m_waitingToStart && !r.m_aligning);
      assert(!r.live && !r.m_framework.manager.followed && !r.HasStreetPosition());
    }
    assert(r.cancelled == 1 && r.m_nextDrivingStep == 0 && r.m_navigation.value("planned").toBool());
    assert(!r.m_navigation.values.count("arrival") && !r.m_navigation.values.count("turnIcon"));
    QDateTime::now = 800000;
    r.UpdateNavigation(12);
    assert(!r.HasJourneyOrigin() && r.m_navigating && !r.live);
    r.guidanceReady = true;
    r.estimate = {{"lat", 10.2}, {"lon", 3.1}, {"accuracy", 9.0}, {"received", 800000.0}};
    r.UpdateNavigation(12);
    assert(r.m_aligning && r.m_building && r.m_navigating && !r.live);
    if (outcome == 1) r.LeaveNavigation();
    if (outcome == 2) r.guidanceReady = false;
    r.m_building = false;
    r.m_built = outcome != 3;
    r.FinishAreaStart();
    if (outcome == 2) {
      assert(r.m_navigating && r.m_startedFromArea && !r.live && !r.m_framework.manager.followed);
      r.guidanceReady = true;
      assert(r.RefreshAreaStart());
      r.m_building = false;
      r.FinishAreaStart();
    }
    if (outcome == 0 || outcome == 2) {
      assert(r.m_navigating && r.live == 1 && r.m_framework.manager.followed == 1);
      r.guidanceReady = false;
      r.UpdateNavigation(12);
      assert(r.live == 1 && r.m_navigating && r.m_navigation.value("planned").toBool());
      assert(r.m_nextDrivingStep == 2 && r.m_lastGuidance.empty());
      assert(!r.m_navigation.values.count("speed") && !r.m_navigation.values.count("distanceToDrivingStep"));
    } else {
      assert(!r.m_navigating && !r.live && !r.m_framework.manager.followed);
    }
    QDateTime::now = 100000;
  }
  // A local estimate can build My Position without setting a live engine fix.
  {
    Routing r;
    finish(r);
    assert(r.m_framework.manager.points.size() == 1);
    r.guidanceReady = false;
    r.estimate = named(40, 2);
    r.OnPlanningPositionAvailable();
    currentStart(r, 40);
    r.BuildCurrent(false);
    assert(r.m_needsBetterOrigin && !r.m_framework.GetCurrentPosition());
    assert(r.m_framework.manager.lastEstimate && r.m_framework.manager.lastEstimate->x == 40);

    r.m_building = false;
    r.start();
    assert(r.m_waitingToStart && !r.m_navigating && r.m_built);
    fix(r, 41);
    r.guidanceReady = false;
    r.OnPositionFound();
    assert(r.m_waitingToStart && !r.m_navigating && r.m_framework.manager.followed == 0);
    r.guidanceReady = true;
    r.estimate = {};
    r.OnPositionFound();
    assert(!r.m_waitingToStart && r.m_startWhenBuilt && r.m_framework.manager.followed == 0);
    r.BuildCurrent(false);
    assert(!r.m_needsBetterOrigin && r.m_framework.manager.lastEstimate->x == 41);
    r.m_building = false;
    r.start();
    assert(r.m_navigating && r.m_framework.manager.followed == 1);
  }
  {
    Routing r;
    r.AddPoint(point(RouteMarkType::Start, 33));
    finish(r);
    r.estimate = named(40, 2);
    r.OnPlanningPositionAvailable();
    r.BuildCurrent(false);
    assert(!r.m_needsBetterOrigin && !r.m_framework.manager.lastEstimate);
    assert(r.m_framework.manager.points.front().m_position.x == 33);
  }
  for(bool navigating:{false,true}) {
    Routing r;fix(r);finish(r);r.m_navigating=navigating;
    r.routeFromPlace();
    assert(r.replacements==1 && !r.m_navigating);
    assert(r.m_framework.manager.points.size()==1);
    assert(r.m_framework.manager.points.front().m_pointType==RouteMarkType::Start);
    assert(r.m_framework.manager.points.front().m_position.x==40);
    assert(r.endpointPrompts==std::vector<int>{Routing::Finish});
    r.OnPositionFound();assert(r.m_framework.manager.points.size()==1);
    r.AddPoint(point(RouteMarkType::Finish,60));
    assert(r.m_framework.manager.points.front().m_position.x==40);
  }
  { Routing r;fix(r);r.AddPoint(point(RouteMarkType::Start,39));finish(r);
    r.routeToPlace();currentStart(r);assert(r.endpointPrompts.empty());
    assert(r.m_framework.manager.points.back().m_position.x==40); }
  { Routing r;r.routeToPlace();assert(r.endpointPrompts==std::vector<int>{Routing::Start});
    assert(r.m_framework.manager.points.size()==1);fix(r);r.OnPositionFound();currentStart(r); }
  { Routing r;r.routeFromPlace();assert(r.endpointPrompts==std::vector<int>{Routing::Finish});
    fix(r);r.OnPositionFound();assert(r.m_framework.manager.points.size()==1);
    assert(r.m_framework.manager.points.front().m_position.x==40); }
  { Routing r;r.m_framework.selected=false;r.routeFromPlace();r.routeToPlace();
    assert(!r.active() && r.endpointPrompts.empty() && r.replacements==0); }
  for(int mode:{Routing::Vehicle,Routing::Pedestrian,Routing::Bicycle,Routing::Transit}) {
    Routing r;r.mode=mode;fix(r);finish(r);currentStart(r);assert(r.builds==1);
    r.OnPositionFound();assert(r.builds==1);
  }
  { Routing r;finish(r);assert(r.m_framework.manager.points.size()==1);
    fix(r);r.OnPositionFound();currentStart(r);assert(r.builds==2);
    r.OnPositionFound();assert(r.builds==2); }
  { Routing r;fix(r);r.AddPoint(point(RouteMarkType::Start,33));finish(r);
    assert(!r.m_framework.manager.points.front().m_isMyPosition);
    fix(r,52);r.OnPositionFound();assert(r.m_framework.manager.points.front().m_position.x==33); }
  { Routing r;finish(r);r.AddPoint(point(RouteMarkType::Start,34));fix(r);r.OnPositionFound();
    assert(r.m_framework.manager.points.front().m_position.x==34); }
  { Routing r;fix(r);finish(r);r.removePoint(0);r.OnPositionFound();
    assert(r.m_framework.manager.points.size()==1 && !r.m_useDefaultStart);
    r.CloseRoute();assert(r.m_useDefaultStart);r.OnPositionFound();assert(!r.active());
    finish(r);currentStart(r); }
  { Routing r;fix(r);finish(r);r.removePlacePoint();r.OnPositionFound();
    assert(r.m_framework.manager.points.size()==1 && !r.m_useDefaultStart); }
  { Routing r;fix(r);r.AddPoint(point(RouteMarkType::Start,35));finish(r);
    assert(r.routeToSavedPlace(Routing::Transit,named(40,2)));currentStart(r);
    assert(r.mode==Routing::Transit && r.m_framework.manager.points.back().m_position.x==40); }
  { Routing r;assert(r.routeToSavedPlace(Routing::Pedestrian,named(40,2)));
    assert(r.m_framework.manager.points.size()==1);fix(r);r.OnPositionFound();currentStart(r); }
  for(bool navigating:{false,true}) {
    Routing r;fix(r);r.m_navigating=navigating;
    QVariantList p{{InputPoint{named(31,1)},InputPoint{named(41,2)}}};
    r.planRoute(Routing::Bicycle,p);assert(!r.m_useDefaultStart);
    r.OnPositionFound();r.setRouterType(Routing::Transit);
    assert(r.m_framework.manager.points.front().m_position.x==31);
  }
  { Routing r;fix(r);r.m_framework.manager.savedPoints={point(RouteMarkType::Start,32),point(RouteMarkType::Finish)};
    r.restoreSavedRoute();r.OnPositionFound();assert(!r.m_useDefaultStart);
    assert(r.m_framework.manager.points.front().m_position.x==32); }
  { Routing r;fix(r);finish(r);r.reverseRoute();r.OnPositionFound();
    assert(!r.m_useDefaultStart && r.m_framework.manager.points.front().m_position.x==10); }
  { Routing r;fix(r);finish(r);r.m_navigating=true;r.m_lastGuidance={"old instruction"};r.m_startWhenBuilt=true;
    assert(r.canReverse());r.reverseRoute();
    assert(!r.m_navigating && r.m_lastGuidance.empty() && !r.m_startWhenBuilt);
    assert(!r.m_useDefaultStart && r.m_framework.manager.points.front().m_position.x==10);
    assert(r.m_framework.manager.points.back().m_isMyPosition); }
  { Routing r;fix(r);finish(r);r.m_building=true;assert(!r.canReverse());r.reverseRoute();currentStart(r); }
  { Routing r;r.AddPoint(point(RouteMarkType::Start,35));assert(!r.canReverse());r.reverseRoute();
    assert(r.m_framework.manager.points.size()==1); }
  { Routing r;fix(r);finish(r);r.movePoint(0,1);r.OnPositionFound();
    assert(!r.m_useDefaultStart && r.m_framework.manager.points.front().m_position.x==10); }
  { Routing r;r.mode=Routing::Ruler;fix(r);finish(r);assert(r.m_framework.manager.points.size()==1);
    r.setRouterType(Routing::Vehicle);currentStart(r); }
  { Routing r;fix(r);r.AddPoint(point(RouteMarkType::Finish,51,true));r.OnPositionFound();
    assert(r.m_framework.manager.points.size()==1);
    assert(r.m_framework.manager.points.front().m_pointType==RouteMarkType::Finish); }
  { Routing r;fix(r);r.AddPoint(point(RouteMarkType::Intermediate));assert(r.m_framework.manager.points.size()==1);
    finish(r);currentStart(r);assert(r.m_framework.manager.points.size()==3); }
  { Routing r;fix(r);finish(r);r.AddPoint(point(RouteMarkType::Start,39));r.OnPositionFound();
    assert(!r.m_framework.manager.points.front().m_isMyPosition);
    assert(r.m_framework.manager.points.front().m_position.x==39);
    r.setStartToMyPosition();currentStart(r); }
  { Routing r;r.m_framework.current=Position{0,0};finish(r);currentStart(r,0); }
  { Routing r;finish(r);r.m_navigating=true;fix(r);r.OnPositionFound();
    assert(r.m_framework.manager.points.size()==1); }
  std::cout<<"Production route-origin methods: modes, no-fix/late-fix, manual override/removal, "
    "saved places, imported routes, reverse/reorder, reset, ruler, zero coordinates, "
    "fresh to/from direction flows and immediate endpoint signals: PASS\n";
}
