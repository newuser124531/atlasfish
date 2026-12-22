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

// Only the journey preview can use a cached neighbourhood estimate.
// Preserve its original clock even when a provider repeats it every second.
inline bool CanStartFromEstimate(double stamp, double accuracy, double now)
{
  return stamp <= now && Fresh(stamp, now, kLastKnownAgeMs) &&
         Measured(accuracy, kMapAccuracyM);
}

// Hybris reports whole seconds. A position from the request's own
// second might have been cached before launch. Time only newer samples.
inline bool NewReceiverFix(double stampMs, double accuracy, double startedMs, double nowMs)
{
  return stampMs > startedMs && stampMs <= nowMs && Fresh(stampMs, nowMs, kGuidanceAgeMs) &&
         Measured(accuracy, kGuidanceAccuracyM);
}

// GeoClue status 2 means acquiring. Never interrupt a running receiver.
inline bool NeedsReceiverStart(int status)
{
  return status == 0 || status == 1;
}
}  // namespace sailfish::positioning
