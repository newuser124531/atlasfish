#pragma once
// Application-owned waypoint order compatibility. No dependency on either map engine.
// Fixed endpoints, bounded search, never increases the geographic path length.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <vector>

namespace atlasfish::route_order
{
struct Point { double lat, lon; };
inline bool Valid(Point const & p)
{
  return std::isfinite(p.lat) && std::isfinite(p.lon) && std::abs(p.lat) <= 90 && std::abs(p.lon) <= 180;
}
inline double Distance(Point const & a, Point const & b)
{
  constexpr double k = 0.017453292519943295;
  double const dlat = std::sin((b.lat-a.lat)*k/2), dlon = std::sin((b.lon-a.lon)*k/2);
  double const h = dlat*dlat+std::cos(a.lat*k)*std::cos(b.lat*k)*dlon*dlon;
  return 12742000*std::asin(std::sqrt(std::clamp(h,0.,1.)));
}
inline std::vector<std::size_t> Reverse(std::size_t n)
{
  std::vector<std::size_t> order(n); std::iota(order.rbegin(),order.rend(),std::size_t{0}); return order;
}
inline std::vector<std::size_t> Optimise(std::vector<Point> const & points)
{
  std::vector<std::size_t> order(points.size()); std::iota(order.begin(),order.end(),std::size_t{0});
  if (points.size()<4 || points.size()>100 || !std::all_of(points.begin(),points.end(),Valid)) return order;
  auto d=[&](std::size_t a,std::size_t b){return Distance(points[a],points[b]);};
  // 2-opt improvements, keeping endpoints. No fabricated road costs; geographic distance only.
  for (unsigned pass=0;pass<16;++pass)
  {
    bool changed=false;
    for (std::size_t i=1;i+2<order.size();++i)
      for (std::size_t j=i+1;j+1<order.size();++j)
      {
        double const old=d(order[i-1],order[i])+d(order[j],order[j+1]);
        double const next=d(order[i-1],order[j])+d(order[i],order[j+1]);
        if (next+0.01<old) { std::reverse(order.begin()+i,order.begin()+j+1); changed=true; }
      }
    if (!changed) break;
  }
  return order;
}
} // namespace atlasfish::route_order
