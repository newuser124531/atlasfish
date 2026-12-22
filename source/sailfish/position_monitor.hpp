// Copyright AtlasFish contributors (2026).
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QElapsedTimer>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPointer>
#include <QTemporaryDir>
#include <QTimer>
#include <QVariantMap>
#include <memory>

namespace sailfish
{
// Accelerometer activity is a short-lived veto against jumps only. A
// stationary sensor cannot establish coordinates or rule out steady travel.
class MotionWindow
{
public:
  void Sample(double x, double y, double z, qint64 now);
  bool Quiet(qint64 now) const { return m_last >= 0 && now - m_last < 800 && now - m_since >= 2500; }

private:
  qint64 m_since = 0, m_last = -1;
  double m_x = 0, m_y = 0, m_z = 0;
};

class PositionMonitor final : public QObject
{
public:
  PositionMonitor();
  void Begin(qint64 started);
  void End();
  void Motion(double x, double y, double z);
  bool KeepCurrent(double lat, double lon, double stamp, double accuracy, double speed, double now) const;
  bool Refines(double stamp, double accuracy, double previous, double previousAccuracy, double now) const;
  void Accepted(QString const & source, double lat, double lon, double stamp, double accuracy, double now);
  QVariantMap Status() const;
  bool Compare(bool enable);

private:
  QElapsedTimer m_elapsed;
  qint64 m_started = 0, m_first = -1, m_latest = -1, m_gap = 0;
  double m_lat = 0, m_lon = 0, m_stamp = 0, m_accuracy = 0, m_lastGoodStamp = 0;
  int m_count = 0;
  QString m_source, m_firstSource;
  MotionWindow m_motion;
  std::unique_ptr<QTemporaryDir> m_directory;
  QLocalServer m_server;
  QPointer<QLocalSocket> m_peer;
  QTimer m_timeout;
};
}  // namespace sailfish
