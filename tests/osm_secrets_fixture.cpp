#include "sailfish/account_settings.hpp"

#include <string>
#include <string_view>

using sailfish::AccountSettings;

@OSM_SLOTS@

namespace settings
{
void Set(std::string_view key, bool saved)
{
  QSettings().setValue(QString::fromLatin1(key.data(), int(key.size())), saved);
}
void Delete(std::string_view key)
{
  QSettings().remove(QString::fromLatin1(key.data(), int(key.size())));
}
}

constexpr std::string_view kStored = "fixture/osmSaved";
constexpr std::string_view kToken = "legacy";
constexpr std::string_view kUserName = "user";
constexpr std::string_view kChangesets = "changesets";
constexpr std::string_view kImageUrl = "image";
QString EditorBinding(std::string const & token) { return QString::fromStdString(token); }
bool ValidToken(QString const & token) { return token.startsWith(QStringLiteral("fixture-")); }
struct Reviews
{
  void linkFailed() {}
  void editorReady(QString const &) {}
  bool linked() const { return true; }
  bool beginLink() { return false; }
  void resumeSaved(bool) { ++restores; }
  bool beginEditorLogout() { return true; }
  void finishEditorLogout(bool removed) { removedEditor = removed; }
  int restores = 0;
  bool removedEditor = false;
};
struct OsmAccount : QObject
{
  void LoadToken(bool);
  void StoreToken(QString const &, bool);
  void WriteToken(QString const &, bool, bool, bool, bool);
  void RemoveToken(bool, bool, std::function<void(int)>);
  void logout();
  void CancelSailNavLogin() {}
  bool busy() const { return m_loggingIn; }
  bool loggedIn() const { return !m_token.empty(); }
  bool canLinkReviews() const { return false; }
  void startBrowser(bool) {}
  void changed() {}
  void busyChanged() {}
  void loginFailed(QString const & message) { error = message; }
  void LoadProfile() {}
  void uploadChanges() {}
  SecretManager * m_secretManager = nullptr;
  Reviews * m_reviews = nullptr;
  bool m_loggingIn = false, m_checkingProfile = false, m_unlockFailed = true;
  int m_profileId = 7;
  std::string m_token;
  QString error;
};

@OSM_METHODS@

int main(int argc, char ** argv)
{
  QCoreApplication app(argc, argv);
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, ".");
  app.setOrganizationName("osm-credentials");
  app.setApplicationName("fixture");
  auto const old = OsmSecretId(false).name;
  auto const next = OsmSecretId(true).name;
  records[old] = "fixture-original";
  records[next] = "fixture-interrupted";
  Reviews reviews;
  OsmAccount first;
  first.m_reviews = &reviews;
  first.StoreToken("fixture-renewed", true);
  assert(OsmSecretSlot() && records.value(next) == "fixture-renewed" && !records.contains(old));
  assert(first.m_token == "fixture-renewed" && !first.m_loggingIn && !first.m_unlockFailed && reviews.restores == 1);
  assert(QSettings().value("fixture/osmSaved").toBool());
  // Reopen from the persisted entry, then refuse a replacement.
  OsmAccount restarted;
  assert(OsmSecretSlot() && records.value(OsmSecretId(OsmSecretSlot()).name) == "fixture-renewed");
  denyWrite = true;
  restarted.StoreToken("fixture-refused", true);
  assert(OsmSecretSlot() && records.value(next) == "fixture-renewed" && !records.contains(old));
  assert(!restarted.m_loggingIn && !restarted.error.isEmpty());
  denyWrite = false;

  restarted.m_reviews = &reviews;
  restarted.m_token = "fixture-renewed";
  protectedSlot = next;
  restarted.error.clear();
  restarted.logout();
  assert(!restarted.loggedIn() && !restarted.busy() && !restarted.error.isEmpty() && reviews.removedEditor);
  assert(OsmSignedOut() && records.value(next) == "fixture-renewed");
  OsmAccount deniedRestart;
  deniedRestart.LoadToken(false);
  assert(!deniedRestart.loggedIn());
  denyWrite = true;
  deniedRestart.StoreToken("fixture-refused", true);
  assert(OsmSignedOut() && !deniedRestart.loggedIn() && records.value(next) == "fixture-renewed");
  denyWrite = false;
  deniedRestart.StoreToken("fixture-recovered-new-slot", true);
  assert(!OsmSignedOut() && !OsmSecretSlot() && deniedRestart.loggedIn());
  assert(records.value(next) == "fixture-renewed" && records.value(old) == "fixture-recovered-new-slot");

  protectedSlot = old;
  AccountSettings().setValue(kOsmSecretSlot, true);
  OsmAccount secondLogout;
  secondLogout.LoadToken(false);
  secondLogout.logout();
  assert(!secondLogout.loggedIn() && !secondLogout.busy() && secondLogout.error.isEmpty());
  assert(OsmSecretSlot() && !records.contains(next) && records.value(old) == "fixture-recovered-new-slot");
  assert(!QSettings().contains("fixture/osmSaved"));

  OsmAccount afterLogout;
  afterLogout.LoadToken(false);
  assert(!afterLogout.loggedIn());
  afterLogout.StoreToken("fixture-recovered", true);
  assert(afterLogout.loggedIn() && !afterLogout.busy() && afterLogout.error.isEmpty());
  assert(!OsmSignedOut() && OsmSecretSlot() && records.value(next) == "fixture-recovered");
  assert(records.value(old) == "fixture-recovered-new-slot");
  afterLogout.StoreToken("fixture-replacement", true);
  assert(!afterLogout.error.isEmpty() && afterLogout.m_token == "fixture-recovered");
  assert(records.value(next) == "fixture-recovered");
  OsmAccount restored;
  restored.LoadToken(false);
  assert(restored.m_token == "fixture-recovered");
  QFile config(AccountSettings().fileName());
  assert(config.open(QIODevice::ReadOnly) && !config.readAll().contains("fixture-recovered"));
}
