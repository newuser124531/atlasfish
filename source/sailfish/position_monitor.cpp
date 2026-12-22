// Copyright AtlasFish contributors (2026).
// SPDX-License-Identifier: Apache-2.0
#include "sailfish/position_monitor.hpp"
#include "sailfish/location_policy.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

namespace sailfish
{
void MotionWindow::Sample(double x, double y, double z, qint64 now)
{
  double const delta = std::hypot(x - m_x, y - m_y, z - m_z);
  double const gravity = std::hypot(x, y, z);
  if (!std::isfinite(gravity) || !std::isfinite(delta) || m_last < 0 || now - m_last >= 800 ||
      std::abs(gravity - 9.81) > 0.6 || delta > 0.45)
    m_since = now;
  m_x = x;
  m_y = y;
  m_z = z;
  m_last = now;
}

PositionMonitor::PositionMonitor()
{
  m_timeout.setSingleShot(true);
  m_timeout.setTimerType(Qt::PreciseTimer);
  connect(&m_timeout, &QTimer::timeout, this, [this] { Compare(false); });
  connect(&m_server, &QLocalServer::newConnection, this, [this] {
    while (auto * socket = m_server.nextPendingConnection())
    {
      socket->setReadBufferSize(1);
      connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
      if (m_peer || !m_timeout.isActive())
        socket->abort();
      else
        m_peer = socket;
    }
  });
}

void PositionMonitor::Begin(qint64 started)
{
  m_started = started;
  m_elapsed.start();
  m_first = m_latest = -1;
  m_lastGoodStamp = m_stamp = m_accuracy = 0;
  m_count = 0;
  m_gap = 0;
  m_source.clear();
  m_firstSource.clear();
  m_motion = {};
}

void PositionMonitor::End()
{
  Compare(false);
  m_started = 0;
  m_lat = m_lon = m_stamp = m_accuracy = m_lastGoodStamp = 0;
  m_elapsed.invalidate();
  m_motion = {};
}

void PositionMonitor::Motion(double x, double y, double z)
{
  if (m_elapsed.isValid())
    m_motion.Sample(x, y, z, m_elapsed.elapsed());
}

bool PositionMonitor::KeepCurrent(double lat, double lon, double stamp, double accuracy, double speed, double now) const
{
  using namespace positioning;
  if (!m_elapsed.isValid() || !Measured(m_accuracy, kGuidanceAccuracyM) || !Fresh(m_stamp, now, 8000) ||
      !Measured(accuracy, kGuidanceAccuracyM) || speed > 1.5)
    return false;
  // Suppress a much wider observation immediately after an accurate one.
  // Never update a timestamp or reduce an uncertainty by averaging providers.
  if (stamp > m_stamp && stamp - m_stamp < 3000 && accuracy > m_accuracy * 3)
    return true;
  if (!m_motion.Quiet(m_elapsed.elapsed()) || accuracy < m_accuracy * 0.6)
    return false;
  double const dy = (lat - m_lat) * 111320;
  double const dx = std::remainder(lon - m_lon, 360.0) * 111320 * std::cos(m_lat * 0.017453292519943295);
  return std::hypot(dx, dy) > 2 * (accuracy + m_accuracy) + 35;
}

bool PositionMonitor::Refines(double stamp, double accuracy, double previous, double previousAccuracy, double now) const
{
  using namespace positioning;
  if (accuracy >= previousAccuracy)
    return false;
  // A measured Wi-Fi response can follow a newer coarse reading. Allow it
  // only while fresh and never rewind past the last precise observation.
  return stamp == previous || (Measured(accuracy, kGuidanceAccuracyM) &&
         previousAccuracy > kGuidanceAccuracyM && stamp > m_lastGoodStamp &&
         stamp <= now && Fresh(stamp, now, kGuidanceAgeMs));
}

void PositionMonitor::Accepted(QString const & source, double lat, double lon, double stamp, double accuracy, double now)
{
  using namespace positioning;
  if (!m_elapsed.isValid())
    return;
  m_source = source;
  m_lat = lat;
  m_lon = lon;
  m_stamp = stamp;
  m_accuracy = accuracy;
  bool const precise = Measured(accuracy, kGuidanceAccuracyM) && stamp <= now && Fresh(stamp, now, kGuidanceAgeMs);
  if (precise && stamp > m_lastGoodStamp)
  {
    m_lastGoodStamp = stamp;
    if (stamp > m_started)
    {
      auto const elapsed = m_elapsed.elapsed();
      if (m_first < 0)
      {
        m_first = std::max<qint64>(0, qint64(now) - m_started);
        m_firstSource = source;
      }
      if (m_latest >= 0)
        m_gap = std::max(m_gap, elapsed - m_latest);
      m_latest = elapsed;
      ++m_count;
    }
  }
  // Coordinates can only reach the explicitly enabled local comparison.
  // There is no disk log, history buffer, TCP listener or remote endpoint.
  if (m_timeout.isActive() && m_peer && m_peer->bytesToWrite() < 4096)
  {
    QJsonObject row{{"received", now}, {"stamp", stamp}, {"accuracy", accuracy},
                    {"lat", lat}, {"lon", lon}, {"source", source}};
    m_peer->write(QJsonDocument(row).toJson(QJsonDocument::Compact) + '\n');
  }
}

QVariantMap PositionMonitor::Status() const
{
  qint64 gap = m_gap;
  if (m_elapsed.isValid() && m_latest >= 0)
    gap = std::max(gap, m_elapsed.elapsed() - m_latest);
  return {{"source", m_source}, {"radius", m_accuracy}, {"first", m_first}, {"firstSource", m_firstSource},
          {"count", m_count}, {"gap", gap}, {"comparison", m_timeout.isActive()},
          {"age", m_stamp ? (QDateTime::currentMSecsSinceEpoch() - m_stamp) / 1000.0 : -1.0}};
}

bool PositionMonitor::Compare(bool enable)
{
  m_timeout.stop();
  if (m_peer)
  {
    m_peer->abort();
    m_peer.clear();
  }
  m_server.close();
  m_directory.reset();
  if (!enable || !m_started)
    return !enable;
  auto const cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
  if (cache.isEmpty() || !QDir().mkpath(cache))
    return false;
  m_directory = std::make_unique<QTemporaryDir>(cache + "/af-XXXXXX");
  if (!m_directory->isValid() || !QFile::setPermissions(m_directory->path(),
        QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner))
    return false;
  m_server.setSocketOptions(QLocalServer::UserAccessOption);
  if (!m_server.listen(m_directory->path() + "/fix"))
    return false;
  m_timeout.start(120000);
  return true;
}
}  // namespace sailfish
