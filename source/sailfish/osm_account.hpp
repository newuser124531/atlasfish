// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#pragma once

#include <Secrets/secretmanager.h>
#include <functional>
#include <string>
#include <QByteArray>
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>

#include <QDateTime>
#include <QObject>
#include <QString>

namespace sailfish
{
class ReviewController;
// Edits are kept locally and uploaded once logged in.
class OsmAccount : public QObject
{
  Q_OBJECT
  Q_PROPERTY(bool canLinkReviews READ canLinkReviews NOTIFY changed)
  Q_PROPERTY(QString sailNavClientId READ sailNavClientId NOTIFY changed)
  Q_PROPERTY(bool loggedIn READ loggedIn NOTIFY changed)
  Q_PROPERTY(bool storedSession READ storedSession NOTIFY changed)
  Q_PROPERTY(bool canUnlock READ canUnlock NOTIFY changed)
  Q_PROPERTY(bool waitingForBrowser READ waitingForBrowser NOTIFY busyChanged)
  Q_PROPERTY(QString userName READ userName NOTIFY changed)
  // -1 until loaded.
  Q_PROPERTY(int changesets READ changesets NOTIFY changed)
  Q_PROPERTY(QString historyUrl READ historyUrl NOTIFY changed)
  Q_PROPERTY(QString notesUrl READ notesUrl NOTIFY changed)
  Q_PROPERTY(QString imageUrl READ imageUrl NOTIFY changed)
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
  Q_PROPERTY(int pendingEdits READ pendingEdits NOTIFY editsChanged)
  // Invalid before the first upload.
  Q_PROPERTY(QDateTime lastUpload READ lastUpload NOTIFY editsChanged)
  Q_PROPERTY(QString registrationUrl READ registrationUrl CONSTANT)

public:
  explicit OsmAccount(QObject * parent = nullptr);

  bool loggedIn() const;
  bool storedSession() const;
  bool canUnlock() const;
  QString userName() const;
  int changesets() const;
  QString historyUrl() const;
  QString notesUrl() const;
  QString imageUrl() const;
  bool waitingForBrowser() const { return !m_atlasfishState.isEmpty(); }
  bool busy() const { return m_loggingIn || m_uploading || m_loginWithReviews || waitingForBrowser(); }
  int pendingEdits() const { return m_pendingEdits; }
  QDateTime lastUpload() const { return m_lastUpload; }
  QString registrationUrl() const;

  // The browser returns the OAuth2 code by a dedicated atlasfish:// link, for LoginWithCode().
  QString sailNavClientId() const;
  Q_INVOKABLE bool setSailNavClientId(QString const & client);
  void setReviewController(ReviewController * controller);
  bool canLinkReviews() const;
  Q_INVOKABLE void loginInBrowser();
  Q_INVOKABLE void cancelBrowserLogin();
  // Emits changed or loginFailed when done.
  void LoginWithCode(QString const & code);
  Q_INVOKABLE void logout();
  // Recounts the pending edits, and uploads them and the notes when logged in.
  Q_INVOKABLE void uploadChanges();
  Q_INVOKABLE void updateEdits();

signals:
  void changed();
  void busyChanged();
  void editsChanged();
  void loginFailed(QString const & message);

private:
  void LoadProfile();
  void LoadToken(bool interactive);
  void StoreToken(QString const & token, bool interactive);
  void WriteToken(QString const & token, bool interactive, bool active, bool slot, bool replaceInactive);
  void RemoveToken(bool slot, bool interactive, std::function<void(int)> done);
  Sailfish::Secrets::SecretManager * m_secretManager = nullptr;
  std::string m_token;
  void CancelSailNavLogin();
  QNetworkAccessManager m_atlasfishNetwork;
  QPointer<QNetworkReply> m_atlasfishReply;
  QElapsedTimer m_atlasfishLoginAge;
  QByteArray m_atlasfishState;
  QByteArray m_atlasfishVerifier;

  bool m_loggingIn = false;
  bool m_unlockFailed = false;
  bool m_checkingProfile = false;
  void startBrowser(bool reviews);
  void verifyExistingEditor(QString const & access, QString const & idToken);
  ReviewController * m_reviews = nullptr;
  bool m_loginWithReviews = false;
  quint64 m_loginSerial = 0;
  quint64 m_profileId = 0;
  bool m_uploading = false;
  int m_pendingEdits = 0;
  QDateTime m_lastUpload;
};
}  // namespace sailfish
