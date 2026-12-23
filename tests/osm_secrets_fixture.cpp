#include <string>
#include <string_view>

@OSM_SLOTS@

namespace settings
{
void Set(std::string_view, bool saved) { QSettings().setValue("fixture/osmSaved", saved); }
}

constexpr std::string_view kStored = "fixture";
QString EditorBinding(std::string const & token) { return QString::fromStdString(token); }
struct Reviews
{
  void linkFailed() {}
  void editorReady(QString const &) {}
  bool linked() const { return true; }
  void resumeSaved(bool) { ++restores; }
  int restores = 0;
};
struct OsmAccount : QObject
{
  void StoreToken(QString const &, bool);
  void WriteToken(QString const &, bool, bool, bool);
  void RemoveToken(bool, bool, std::function<void(int)>);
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
  QFile config(QSettings().fileName());
  assert(config.open(QIODevice::ReadOnly) && !config.readAll().contains("fixture-renewed"));
}
