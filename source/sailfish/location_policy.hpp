#pragma once

#include <cmath>

namespace sailfish::positioning
{
inline constexpr int kClockSkewMs = 5000;
inline constexpr int kMapAgeMs = 30000;
inline constexpr int kGuidanceAgeMs = 20000;
// A local network reading can follow the map and start a journey. It
// cannot advance turns or record a track until street-level fixes arrive.
inline constexpr int kMapAccuracyM = 350;
inline constexpr int kGuidanceAccuracyM = 100;
inline constexpr int kPlanningAccuracyM = 1500;
inline constexpr int kLastKnownAgeMs = 300000;
inline constexpr int kCoarsePreviewAccuracyM = 10000;

inline bool Fresh(double stamp, double now, int maxAge)
{
  return std::isfinite(stamp) && stamp > 0 && stamp <= now + kClockSkewMs && now - stamp < maxAge;
}

inline bool Newer(double stamp, double previous, double now)
{
  return stamp > previous || previous > now + kClockSkewMs;
}

inline bool Measured(double accuracy, int limit)
{
  return std::isfinite(accuracy) && accuracy > 0 && accuracy <= limit;
}
}  // namespace sailfish::positioning
