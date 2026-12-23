#pragma once
#include "sailfish/review_api.hpp"
#include "sailfish/review_store.hpp"
#include <QElapsedTimer>
#include <QTimer>
#include <memory>
#include <utility>

namespace sailfish
{
class ReviewController : public QObject
{
  Q_OBJECT
  Q_PROPERTY(QString subject READ subject NOTIFY changed)
  Q_PROPERTY(QString title READ title NOTIFY changed)
  Q_PROPERTY(double stars READ stars NOTIFY changed)
  Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
  Q_PROPERTY(QVariantList drafts READ drafts NOTIFY changed)
  Q_PROPERTY(QVariantList published READ published NOTIFY changed)
  Q_PROPERTY(QString account READ account NOTIFY changed)
  Q_PROPERTY(QString did READ did NOTIFY changed)
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(int storageError READ storageError NOTIFY changed)
  Q_PROPERTY(double updated READ updated NOTIFY changed)
  Q_PROPERTY(bool online READ online NOTIFY changed)
  Q_PROPERTY(QString sourceKey READ sourceKey NOTIFY changed)
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
  Q_PROPERTY(bool loading READ loading NOTIFY changed)
  Q_PROPERTY(bool waiting READ waiting NOTIFY changed)
  Q_PROPERTY(bool linked READ linked NOTIFY changed)
  Q_PROPERTY(bool locked READ locked NOTIFY changed)
  Q_PROPERTY(bool reviewed READ reviewed NOTIFY changed)

public:
  ReviewController(review::Services * services, QString const & directory);
  static ReviewController * instance();
  review::Index ratings() const { return m_index; }
  void select(QString const & subject, QString const & title, QVariantList const & offline);
  void callback(QString const & url);
  QString subject() const { return m_subject; }
  QString title() const { return m_title; }
  double stars() const { return m_stars; }
  QVariantList rows() const { return m_rows; }
  QVariantList drafts() const { return m_store.drafts(); }
  QVariantList published() const { return m_published; }
  QString account() const { return m_account; }
  QString did() const { return m_did; }
  QString message() const { return m_message; }
  int storageError() const { return m_storageError; }
  double updated() const { return m_updated; }
  bool online() const { return m_online; }
  QString sourceKey() const { return m_live ? "rv_live" : m_updated ? "rv_cached" : "rv_map"; }
  bool busy() const { return m_busy || m_editorLeaving; }
  bool loading() const { return m_loading; }
  bool waiting() const { return m_linking || !m_state.isEmpty(); }
  bool linked() const { return m_linked; }
  // Native boundary only. Credentials never enter the QML context.
  bool beginLink(bool renewEditor = false);
  bool resumeSaved(bool interactive);
  bool editorCallbackAccepted();
  void exchange(QString const & idToken, QString const & binding);
  void editorReady(QString const & binding);
  bool beginEditorLogout();
  void finishEditorLogout(bool removed);
  void linkFailed(QString const & key = QStringLiteral("cmf_link_failed"));
  bool reviewed() const { return !m_did.isEmpty() && !m_subject.isEmpty() && !own(m_subject).isEmpty(); }
  bool locked() const { return m_saved && m_did.isEmpty(); }

  Q_INVOKABLE void login();
  Q_INVOKABLE void cancel();
  Q_INVOKABLE void logout();
  Q_INVOKABLE void refresh();
  Q_INVOKABLE void refreshMine();
  Q_INVOKABLE void clearCache();
  Q_INVOKABLE bool canManage(QVariantMap const & row) const;
  void setPlaceOpener(std::function<bool(review::Place const &)> open) { m_openPlace = std::move(open); }
  Q_INVOKABLE QVariantMap editor(QString const & subject, QString const & root = QString()) const;
  Q_INVOKABLE bool save(QString const & subject, double stars, QString const & text, QString const & name,
                        QString const & root = QString());
  Q_INVOKABLE void discard(QString const & subject);
  Q_INVOKABLE void publish(QString const & subject);
  Q_INVOKABLE void remove(QString const & subject, QString const & root);
  Q_INVOKABLE bool locate(QString const & subject);
signals:
  void changed();
  void ratingsChanged();
  void linkCancelled();
  void submitted(QString subject);
private:
  struct Fetch;
  void page(std::shared_ptr<Fetch> const & job);
  void beginRead(QString const & sub, QString const & did, QVariantMap const & draft = {}, bool deleting = false);
  void write(std::shared_ptr<Fetch> const & job, QVariantList const & rows);
  void finish(std::shared_ptr<Fetch> const & job, QVariantList const & rows, QVariantMap const & result);
  void authenticate(QString const & token, QString const & expectedDid, bool restoring,
                    QString const & binding = {}, bool quiet = false);
  void completeExchange();
  void revoke(QString const & token);
  void rememberSession(QString const & binding);
  void retrySessionRestore(int minimumDelay = 0);
  void expire();
  void present();
  void cancelRead();
  void updateNetwork();
  void browserTimedOut();
  void scheduleRefresh();
  void status(QString const & key, int storageError = 0);
  void fail(QString const & key, int storageError = 0);
  void indexChanged();
  QVariantMap own(QString const & sub, QString const & root = {}) const;
  QVariantMap findOwn(QVariantList const & rows, QString const & sub, QString const & root = {}) const;
  bool known(QString const & sub) const;
  review::Services * m_services;
  std::function<bool(review::Place const &)> m_openPlace;
  review::Store m_store;
  review::Index m_index;
  QString m_subject, m_title, m_message, m_state, m_token, m_account, m_did;
  QString m_signerKey;
  int m_storageError = 0;
  QVariantList m_offline, m_rows, m_published;
  QTimer m_loginDeadline, m_networkCheck, m_refreshTimer, m_restoreTimer;
  QElapsedTimer m_clock;
  qint64 m_browserExpires = 0;
  qint64 m_nextRequest = 0, m_nextAuto = 0;
  double m_updated = 0, m_stars = 0;
  // An opaque session binding is only persisted inside the encrypted review secret.
  QString m_editorBinding, m_expectedBinding, m_pendingToken, m_pendingDid;
  bool m_linking = false, m_linked = false, m_editorLeaving = false, m_forget = false;
  bool m_reauthenticate = false;
  int m_restoreRetries = 0;
  bool m_online = false, m_live = false;
  bool m_busy = false, m_loading = false, m_saved = false;
  quint64 m_generation = 0, m_exchangeId = 0;
};
}
