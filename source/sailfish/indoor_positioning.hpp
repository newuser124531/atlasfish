// Copyright AtlasFish contributors (2026).
// SPDX-License-Identifier: Apache-2.0
#pragma once

#ifndef Q_MOC_RUN
#include "sailfish/radio_observation.hpp"
#include "platform/location.hpp"
#endif
#include <QObject>
#include <QTimer>
#include <QPointer>
#include <QElapsedTimer>
#include <QVariantMap>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;
class QDBusMessage;

namespace sailfish
{
class IndoorPositioning final : public QObject
{
  Q_OBJECT

public:
  IndoorPositioning();
  ~IndoorPositioning() override;
  void SetActive(bool active);
  void Configure(bool enabled, QString const & key);
  void PreciseSatellite() { m_satellite.start(); }
  QVariantMap Status() const;
  static radio::Policy Policy();

signals:
  void positionUpdated(location::GpsInfo const & info, QString const & source);

private:
  struct Lookup
  {
    QPointer<QNetworkReply> reply;
    QString status;
    qint64 due = 0;
  };
  void Cancel();
  void Schedule();
  void Post(radio::Provider provider, Lookup & lookup, QByteArray const & payload);
  void Complete(Lookup & lookup, QString const & status, int retryMs);
  void Begin();
  void ReadCell(QStringList paths);
  void Submit();
  void Finish(QString const & status, int retryMs);
  void Call(QString const & service, QString const & path, QString const & iface, QString const & method,
            int timeout, std::function<void(QDBusMessage const &)> done);
  QNetworkAccessManager * m_http = nullptr;
  Lookup m_beacon, m_here;
  QTimer m_timer;
  QElapsedTimer m_satellite, m_cycle, m_clock;
  bool m_enabled = false;
  radio::Cell m_cell;
  QStringList m_macs;
  QString m_key, m_status;
  quint64 m_generation = 0;
  qint64 m_stamp = 0;
  int m_posts = 0;
  bool m_active = false, m_wifiDone = false, m_cellDone = false;
};
}  // namespace sailfish
