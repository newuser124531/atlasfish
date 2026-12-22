#pragma once

#include "sailfish/location_policy.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

namespace sailfish::area
{
// A possible interval on the planned path, never a corrected GPS position.
struct Match
{
  int step;
  double along;
  double remaining;
};

// Compare every part of the route that intersects the uncertainty circle.
// A nearest-point search alone would pick a side at junctions and switchbacks.
// Points are in Mercator coordinates. Segment ends and turn ends are cumulative metres.
template <typename Points, typename Point>
std::optional<Match> Locate(Points const & points, std::vector<double> const & ends,
                            std::vector<double> const & turns, Point const & centre,
                            double metresPerUnit, double accuracy)
{
  if (points.size() < 2 || ends.size() + 1 != points.size() || turns.empty() ||
      !positioning::Measured(accuracy, positioning::kMapAccuracyM) ||
      !std::isfinite(metresPerUnit) || metresPerUnit <= 0 ||
      !std::isfinite(centre.x) || !std::isfinite(centre.y))
    return {};

  double const radius = accuracy * 1.1 + 10.0;
  double const reach = radius / metresPerUnit;
  double low = ends.back(), high = 0, nearest = radius * radius, along = 0;
  bool found = false;
  for (std::size_t i = 0; i < ends.size(); ++i)
  {
    auto const & a = points[i];
    auto const & b = points[i + 1];
    if (std::min(a.x, b.x) > centre.x + reach || std::max(a.x, b.x) < centre.x - reach ||
        std::min(a.y, b.y) > centre.y + reach || std::max(a.y, b.y) < centre.y - reach)
      continue;

    double const dx = (b.x - a.x) * metresPerUnit, dy = (b.y - a.y) * metresPerUnit;
    double const ax = (a.x - centre.x) * metresPerUnit, ay = (a.y - centre.y) * metresPerUnit;
    double const length2 = dx * dx + dy * dy;
    double const t = length2 > 0 ? std::clamp(-(ax * dx + ay * dy) / length2, 0.0, 1.0) : 0.0;
    double const x = ax + t * dx, y = ay + t * dy;
    double const distance2 = x * x + y * y;
    if (!std::isfinite(distance2) || distance2 > radius * radius)
      continue;
    double const start = i ? ends[i - 1] : 0.0;
    double const here = start + t * (ends[i] - start);
    if (!std::isfinite(here) || ends[i] < start)
      return {};
    low = std::min(low, std::max(start, here - radius));
    high = std::max(high, std::min(ends[i], here + radius));
    if (distance2 <= nearest)
    {
      nearest = distance2;
      along = here;
    }
    found = true;
  }
  if (!found || high - low > 3 * radius || nearest > accuracy * accuracy)
    return {};
  auto const next = std::lower_bound(turns.begin(), turns.end(), low);
  if (next == turns.end() || *next <= high)
    return {};
  return Match{static_cast<int>(next - turns.begin()), along, *next - along};
}

// Two consistent, moving observations are needed before changing the displayed
// turn. A new timestamp on the same cell estimate cannot establish movement.
class Tracker
{
public:
  bool Observe(std::optional<Match> const & fix, double stamp, double now, double accuracy,
               int current, double maxSpeed)
  {
    if (!positioning::CanStartFromEstimate(stamp, accuracy, now) ||
        !positioning::Fresh(stamp, now, positioning::kGuidanceAgeMs) ||
        accuracy <= positioning::kGuidanceAccuracyM || stamp <= m_lastSeen)
      return false;
    m_lastSeen = stamp;
    if (!fix || fix->step < current)
    {
      m_candidate.reset();
      return false;
    }
    if (!m_candidate || m_candidate->step != fix->step || stamp - m_stamp >= positioning::kGuidanceAgeMs)
    {
      Remember(*fix, stamp);
      return false;
    }
    double const metres = fix->along - m_candidate->along;
    double const seconds = (stamp - m_stamp) / 1000.0;
    if (metres < -10.0 || metres > 10.0 + maxSpeed * seconds)
    {
      Remember(*fix, stamp);
      return false;
    }
    if (seconds < 1.0 || metres < std::max(12.0, accuracy * 0.1))
      return false;
    Remember(*fix, stamp);
    return true;
  }

private:
  void Remember(Match const & fix, double stamp)
  {
    m_candidate = fix;
    m_stamp = stamp;
  }

  std::optional<Match> m_candidate;
  double m_stamp = 0;
  double m_lastSeen = 0;
};
}  // namespace sailfish::area
