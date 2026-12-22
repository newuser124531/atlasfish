// Copyright AtlasFish contributors (2026).
// SPDX-License-Identifier: Apache-2.0

#pragma once

#ifndef Q_MOC_RUN
#include "platform/location.hpp"
#endif

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

namespace sailfish
{
// Owns a reference to Sailfish's GNSS provider independently of the GeoClue master.
class GnssLocationSource final : public QObject
{
  Q_OBJECT

public:
  GnssLocationSource();
  ~GnssLocationSource() override;
  bool Start();
  void EnsureReference();

signals:
  void positionUpdated(location::GpsInfo const &);
  void referenceUnavailable();
  void receiverChanged(QVariantMap const & status);

private slots:
  void OnPosition(QDBusMessage const & message);
  void OnVelocity(int fields, int stamp, double knots, double bearing, double climb);
  void OnStatus(int status);
  void OnSatellites(QDBusMessage const & message);

private:
  void RequestPosition();
  void CheckReceiver(bool recover);
  void Report();
  QString const m_connectionName;
  QDBusConnection m_bus;
  QDBusServiceWatcher m_providerWatcher;
  QTimer m_restart;
  QTimer m_watchdog;
  QElapsedTimer m_elapsed;
  qint64 m_startedMs = 0;
  qint64 m_firstFixMs = -1;
  double m_firstAccuracy = 0;
  double m_lastFixStamp = 0;
  int m_status = -1;
  int m_used = -1;
  int m_visible = -1;
  bool m_statusPending = false;
  bool m_readPending = false;
  bool m_listening = false;
  bool m_referencePending = false;
  bool m_referenced = false;
  unsigned m_ownerGeneration = 0;
  int m_velocityStamp = 0;
  double m_speed = -1;
  double m_bearing = -1;
};
}  // namespace sailfish
