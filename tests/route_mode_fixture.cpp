#include <algorithm>
#include <cassert>
#include <optional>

#define emit

namespace routing
{
enum class RouterType { Vehicle, Pedestrian, Bicycle, Transit, Ruler };
}

std::optional<int> OptionsVehicle(int) { return 1; }

namespace RoutingOptions
{
using OptionType = int;
void SetTemporaryOptions(int, OptionType) {}
}

struct Manager
{
  void SetRouter(routing::RouterType type) { selected = type; }
  void SetLastUsedRouter(routing::RouterType type) { last = type; }
  int GetRoutePointsCount() { return 2; }
  routing::RouterType selected = routing::RouterType::Transit;
  routing::RouterType last = routing::RouterType::Transit;
};

struct Framework
{
  Manager manager;
  Manager & GetRoutingManager() { return manager; }
};

struct Routing
{
  enum Type { Vehicle, Pedestrian, Bicycle, Transit, Ruler };
  enum class AlternativePhase { Idle, Base };
  Framework m_framework;
  bool m_modeSelected = false;
  bool m_startWhenBuilt = false;
  bool waitingToStart = false;
  bool m_navigating = false;
  int m_selectedAlternative = -1;
  int m_activeMask = 0;
  int m_journeyOptionsType = -1;
  std::optional<bool> m_journeyOptimize;
  AlternativePhase m_alternativePhase = AlternativePhase::Idle;
  int builds = 0;
  int modeChanges = 0;

  bool modeSelected() const { return m_modeSelected; }
  int routerType() const { return static_cast<int>(m_framework.manager.last); }
  int journeyAvoidRoads() const { return 0; }
  void setRouterType(int type);
  void UseRouter(int type);
  void Build();
  void BuildCurrent(bool) { ++builds; }
  void SetDrivingRecoveryPending(bool) {}
  void SetWaitingToStart(bool waiting) { waitingToStart = waiting; }
  bool EnsureDefaultStart() { return false; }
  void ResetAlternatives() {}
  void pointsChanged() {}
  void routerTypeChanged() { ++modeChanges; }
  void optionsChanged() {}
};

@PRODUCTION_METHODS@

int main()
{
  Routing draft;
  assert(draft.routerType() == Routing::Transit && !draft.modeSelected());
  draft.Build();
  assert(draft.builds == 0);
  draft.setRouterType(-1);
  assert(!draft.modeSelected() && draft.builds == 0);
  draft.setRouterType(Routing::Transit);
  assert(draft.modeSelected() && draft.builds == 1 && draft.modeChanges == 1);
  draft.setRouterType(Routing::Transit);
  assert(draft.builds == 1);
  draft.waitingToStart = true;
  draft.setRouterType(Routing::Bicycle);
  assert(draft.routerType() == Routing::Bicycle && draft.builds == 2 && !draft.waitingToStart);

  Routing directRequest;
  directRequest.UseRouter(Routing::Vehicle);
  directRequest.Build();
  assert(directRequest.modeSelected() && directRequest.builds == 1);
}
