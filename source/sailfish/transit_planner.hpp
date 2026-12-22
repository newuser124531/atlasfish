#pragma once

#include <QObject>
#include <QByteArray>
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QNetworkConfigurationManager>
#include <QPointer>
#include <QNetworkReply>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QUrl>
#include <QUrlQuery>
#include <Secrets/secretmanager.h>

namespace sailfish
{
// Online itinerary snapshots. Intentionally independent of the offline routing manager.
class TransitPlanner : public QObject
{
  Q_OBJECT
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
  Q_PROPERTY(bool networkFallback READ networkFallback NOTIFY changed)
  Q_PROPERTY(bool packBusy READ packBusy NOTIFY packChanged)
  Q_PROPERTY(QString packMessage READ packMessage NOTIFY packChanged)
  Q_PROPERTY(QString error READ error NOTIFY changed)
  Q_PROPERTY(QVariantList itineraries READ itineraries NOTIFY changed)
  Q_PROPERTY(QVariantMap refreshed READ refreshed NOTIFY changed)
  Q_PROPERTY(QString provider READ provider NOTIFY changed)
  Q_PROPERTY(bool hasHereKey READ hasHereKey NOTIFY changed)
  Q_PROPERTY(bool credentialBusy READ credentialBusy NOTIFY changed)
  Q_PROPERTY(QString credentialMessage READ credentialMessage NOTIFY changed)
  Q_PROPERTY(bool hereAllowed READ hereAllowed NOTIFY changed)
  Q_PROPERTY(QString lastTiming READ lastTiming NOTIFY changed)
  Q_PROPERTY(QString preferredProvider READ preferredProvider NOTIFY changed)
  Q_PROPERTY(bool hardwareKeys READ hardwareKeys NOTIFY changed)
  Q_PROPERTY(QStringList cityModules READ cityModules NOTIFY changed)
  Q_PROPERTY(QVariantList departureRows READ departureRows NOTIFY changed)
  Q_PROPERTY(QString boardName READ boardName NOTIFY changed)
  Q_PROPERTY(qint64 boardUpdated READ boardUpdated NOTIFY changed)
  Q_PROPERTY(QVariantMap preferences READ preferences NOTIFY changed)
  Q_PROPERTY(bool liveJourneyUpdates READ liveJourneyUpdates WRITE setLiveJourneyUpdates NOTIFY changed)
  Q_PROPERTY(QVariantMap defaultPreferences READ defaultPreferences NOTIFY changed)
  Q_PROPERTY(bool hasSavedJourney READ hasSavedJourney NOTIFY changed)

public:
  explicit TransitPlanner(QObject * parent = nullptr);
  ~TransitPlanner() override;
  bool busy() const { return !m_reply.isNull() || m_networkFallback; }
  bool networkFallback() const { return m_networkFallback; }
  Q_INVOKABLE bool networkOffline() const;
  Q_INVOKABLE bool requestOfflineNetwork();
  Q_INVOKABLE QString networkData(QVariantList const & endpoints) const;
  Q_INVOKABLE QVariantMap networkPackInfo(QString const & city) const;
  Q_INVOKABLE void setNetworkResults(QVariantList const & routes, QString const & error);
  QString error() const { return m_error; }
  QVariantList itineraries() const { return m_itineraries; }
  QVariantMap refreshed() const { return m_refreshed; }
  QString provider() const { return m_provider; }
  // C++ only. The key stays out of scripts, settings and diagnostics.
  QString positioningKey() const { return m_hereAllowed ? m_hereKey : QString(); }
  bool hasHereKey() const { return !m_hereKey.isEmpty(); }
  bool hereAllowed() const { return m_hereAllowed; }
  QString lastTiming() const { return m_lastTiming; }
  Q_INVOKABLE void setHereAllowed(bool allowed);

  QString preferredProvider() const { return m_preferredProvider; }
  bool hardwareKeys() const { return m_hardwareKeys; }
  Q_INVOKABLE void setPreferredProvider(QString const & provider);
  Q_INVOKABLE QString sessionCredential(QString const & name) const;
  Q_INVOKABLE bool setSessionCredential(QString const & name, QString const & value);
  Q_INVOKABLE void clearSessionCredentials();
  Q_INVOKABLE void setHardwareKeys(bool enabled);
  QStringList cityModules() const;
  Q_INVOKABLE bool setCityModule(QString const & city, bool enabled);
  Q_INVOKABLE void requestRegional(QString const & provider, QVariantList const & endpoints, int mode, QString const & dateTime);
  QVariantList departureRows() const { return m_departureRows; }
  QString boardName() const { return m_boardName; }
  qint64 boardUpdated() const { return m_boardUpdated; }
  QVariantMap preferences() const { return m_preferences; }
  bool liveJourneyUpdates() const;
  void setLiveJourneyUpdates(bool enabled);
  QVariantMap defaultPreferences() const { return m_defaultPreferences; }
  bool hasSavedJourney() const;
  Q_INVOKABLE void setPreferences(QVariantMap const & prefs);
  Q_INVOKABLE void setDefaultPreferences(QVariantMap const & prefs);
  Q_INVOKABLE void resetPreferences();
  Q_INVOKABLE QStringList localPacks() const;
  Q_INVOKABLE QString localPackDirectory() const;
  bool packBusy() const { return !m_packReply.isNull() || m_packConverting; }
  QString packMessage() const { return m_packMessage; }
  Q_INVOKABLE void downloadPack(QString const & key);
  Q_INVOKABLE void cancelPack();
  Q_INVOKABLE void finishPack(QString const & generation, QVariantMap const & pack, QString const & error);
  Q_INVOKABLE QVariantMap personalPlace(QString const & key) const;
  Q_INVOKABLE bool setPersonalPlace(QString const & key, QVariantMap const & place);
  Q_INVOKABLE void clearPersonalPlace(QString const & key);
  Q_INVOKABLE QVariantMap readLocalPack(QString const & name) const;
  Q_INVOKABLE void setLocalResults(QVariantList const & routes, QString const & error);
  Q_INVOKABLE void departures(QVariantMap const & stop, qint64 time);
  Q_INVOKABLE bool saveJourney(QVariantMap const & journey, QVariantList const & endpoints);
  Q_INVOKABLE bool saveJourneyAt(QVariantMap const & journey, QVariantList const & endpoints, int leg);
  Q_INVOKABLE QVariantMap loadJourney() const;
  Q_INVOKABLE bool deleteJourney();
  Q_INVOKABLE bool saveFavouriteStop(QVariantMap const & stop);
  Q_INVOKABLE QVariantList favouriteStops() const;
  Q_INVOKABLE void removeFavouriteStop(int index);

  // mode: 0 depart now, 1 depart at, 2 arrive by; dateTime is device-local yyyy-MM-dd HH:mm.
  Q_INVOKABLE void request(QVariantList const & endpoints, int mode, QString const & dateTime);
  Q_INVOKABLE void requestHere(QVariantList const & endpoints, int mode, QString const & dateTime,
                               QString const & apiKey);
  Q_INVOKABLE void forgetHereKey();
  Q_INVOKABLE void loadHereKey(bool allowInteraction = false);
  Q_INVOKABLE bool storeHereKey(QString const & value);
  bool credentialBusy() const { return m_credentialBusy; }
  QString credentialMessage() const { return m_credentialMessage; }
  Q_INVOKABLE void refresh(QString const & itineraryId);
  Q_INVOKABLE void cancel();
  Q_INVOKABLE QString defaultDateTime() const;

signals:
  void changed();
  void packChanged();
  void packTablesReady(QString generation, QVariantMap tables, QVariantMap meta);

private:
  void FinishCredential(QString const & message);
  void Fail(QString const & message);
  void BeginNetworkFallback();
  void Fetch(QUrl const & url, int mode, bool refreshing, bool here = false, bool board = false);
  void ApplyPreferences(QUrlQuery & query) const;
  void RankItineraries();
  QNetworkAccessManager m_network;
  QNetworkConfigurationManager m_bearer;
  bool m_networkFallback = false;
  QPointer<QNetworkReply> m_packReply;
  QByteArray m_packBody;
  QString m_packMessage, m_packKey;
  quint64 m_packGeneration = 0;
  bool m_packConverting = false;
  QPointer<QNetworkReply> m_reply;
  QElapsedTimer m_lastRequest;
  QElapsedTimer m_lastTransitousSearch;
  QElapsedTimer m_lastHereSearch;
  QString m_lastTiming;
  bool m_hereAllowed = false;
  QByteArray m_body;
  QVariantList m_itineraries;
  QVariantMap m_refreshed;
  QVariantList m_departureRows;
  QString m_boardName;
  qint64 m_boardUpdated = 0;
  QVariantMap m_preferences;
  QVariantMap m_defaultPreferences;
  QString m_error;
  QString m_provider = QStringLiteral("Transitous");
  QString m_hereKey;
  Sailfish::Secrets::SecretManager * m_secretManager = nullptr;
  bool m_credentialBusy = false;
  QString m_credentialMessage;
  QString m_preferredProvider = QStringLiteral("Transitous");
  bool m_hardwareKeys = false;
  QVariantMap m_sessionKeys;
};
}  // namespace sailfish
