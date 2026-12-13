#pragma once

#include <QObject>
#include <QByteArray>
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QUrl>
#include <QVariant>

namespace sailfish
{
// Explicit, read-only regional data requests. No cross-provider trip matching or credentials on disk.
class RegionalTransit : public QObject
{
  Q_OBJECT
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
  Q_PROPERTY(QString error READ error NOTIFY changed)
  Q_PROPERTY(QString kind READ kind NOTIFY changed)
  Q_PROPERTY(QVariant payload READ payload NOTIFY changed)
  Q_PROPERTY(qint64 received READ received NOTIFY changed)
public:
  explicit RegionalTransit(QObject * parent = nullptr);
  ~RegionalTransit() override;
  bool busy() const { return !m_reply.isNull(); }
  QString error() const { return m_error; }
  QString kind() const { return m_kind; }
  QVariant payload() const { return m_payload; }
  qint64 received() const { return m_received; }
  Q_INVOKABLE void nearbyTfL(double lat, double lon, QString const & key);
  Q_INVOKABLE void searchTfL(QString const & name, QString const & key);
  Q_INVOKABLE void arrivalsTfL(QString const & stopId, QString const & key);
  Q_INVOKABLE void statusTfL(QString const & key);
  Q_INVOKABLE void busTmb(QString const & stop, QString const & line, QString const & appId, QString const & key);
  Q_INVOKABLE void cancel();
signals:
  void changed();
private:
  bool begin(QString const & kind);
  void fetch(QUrl const & url);
  void fail(QString const & error);
  void abort();
  QNetworkAccessManager m_network;
  QPointer<QNetworkReply> m_reply;
  QElapsedTimer m_rate;
  QByteArray m_body;
  QString m_error, m_kind;
  QVariant m_payload;
  qint64 m_received = 0;
};
}  // namespace sailfish
