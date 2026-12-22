#include <cassert>
#include <cmath>
#include <memory>
#include <optional>

#define emit

struct QPointF
{
  double x, y;
  bool operator==(QPointF const & other) const { return x == other.x && y == other.y; }
  bool operator!=(QPointF const & other) const { return !(*this == other); }
};

namespace m2 { using PointD = QPointF; }

struct Screen
{
  double offset = 0;
  bool behind = false;
  m2::PointD GtoP(m2::PointD point) const { return {point.x + offset, point.y}; }
  bool IsReverseProjection3d(m2::PointD) const { return behind; }
  m2::PointD PtoP3d(m2::PointD point) const { return {point.x, point.y * 2}; }
};

struct Engine
{
  std::shared_ptr<Screen> screen = std::make_shared<Screen>();
  std::shared_ptr<Screen const> SailNavScreen() const { return screen; }
};

struct Place
{
  m2::PointD location{120, 55};
  m2::PointD GetMercator() const { return location; }
};

struct Framework
{
  Place place;
  Engine engine;
  bool open = true;
  bool HasPlacePageInfo() const { return open; }
  Place const & GetCurrentPlacePageInfo() const { return place; }
  Engine const * GetDrapeEngine() const { return &engine; }
};

struct MapItem
{
  Framework m_framework;
  std::optional<m2::PointD> m_searchSelection;
  std::optional<m2::PointD> m_approximateLocation;
  QPointF m_searchSelectionPixel{-1, -1};
  int changes = 0;
  void markSearchSelection();
  bool isSearchSelection() const;
  void clearSearchSelection();
  void UpdateSearchSelectionPixel();
  QPointF ProjectMapPoint(m2::PointD const & mercator) const;
  m2::PointD const * ApproximateLocation() const { return m_approximateLocation ? &*m_approximateLocation : nullptr; }
  void UpdateApproximatePositionPixel() {}
  void OnMapFramePresented();
  void searchSelectionPixelChanged() { ++changes; }
  void update() {}
};

@PRODUCTION_METHODS@

int main()
{
  MapItem map;
  QPointF const hidden{-1, -1};
  map.OnMapFramePresented();
  assert(map.m_searchSelectionPixel == hidden && map.changes == 0);
  map.markSearchSelection();
  assert(map.isSearchSelection() && (map.m_searchSelectionPixel == QPointF{120, 110}));
  map.m_framework.engine.screen->offset = 35;
  map.OnMapFramePresented();
  assert((map.m_searchSelectionPixel == QPointF{155, 110}) && map.changes == 2);
  map.OnMapFramePresented();
  assert(map.changes == 2);
  map.m_framework.engine.screen->behind = true;
  map.OnMapFramePresented();
  assert(map.m_searchSelectionPixel == hidden);
  map.m_framework.engine.screen->behind = false;
  map.m_framework.place.location = {121, 55};
  map.OnMapFramePresented();
  assert(!map.isSearchSelection() && map.m_searchSelectionPixel == hidden);
  map.markSearchSelection();
  assert((map.m_searchSelectionPixel == QPointF{156, 110}));
  map.m_framework.open = false;
  map.clearSearchSelection();
  assert(!map.isSearchSelection() && map.m_searchSelectionPixel == hidden);
}
