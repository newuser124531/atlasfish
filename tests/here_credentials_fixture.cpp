#include <QCoreApplication>
#include <QFile>
#include <QMap>
#include <QRegularExpression>
#include <QSettings>
#include <cassert>
#include <functional>

namespace Sailfish::Secrets
{
struct Result
{
  enum Code { Succeeded, Failed };
  enum Error { NoError, InvalidSecretError, SecretAlreadyExistsError, PermissionsError };
  Error error;
  Code code() const { return error == NoError ? Succeeded : Failed; }
  Error errorCode() const { return error; }
};
struct SecretManager : QObject
{
  using QObject::QObject;
  enum { DefaultStoragePluginName, DefaultEncryptionPluginName, DeviceLockKeepUnlocked,
         OwnerOnlyMode, SystemInteraction, PreventInteraction };
};
struct Secret
{
  struct Identifier
  {
    Identifier(QString n, QString, int) : name(n) {}
    QString name;
  };
  enum { TypeBlob };
  explicit Secret(Identifier id) : name(id.name) {}
  void setType(int) {}
  void setData(QByteArray const & bytes) { content = bytes; }
  QByteArray data() const { return content; }
  QString name;
  QByteArray content;
};
QMap<QString, QByteArray> records;
bool denyWrite = false, denyRemoval = false;
QString protectedSlot;
int writes = 0;
struct Request : QObject
{
  using QObject::QObject;
  enum { Finished };
  int status() const { return Finished; }
  virtual void startRequest() = 0;
  Result result() const { return outcome; }
  void setManager(SecretManager *) {}
  void setUserInteractionMode(int) {}
  void setIdentifier(Secret::Identifier const & id) { name = id.name; }
  void complete(Result::Error error) { outcome.error = error; setObjectName("finished"); }
  Result outcome{Result::NoError};
  QString name;
};
struct StoreSecretRequest : Request
{
  using Request::Request;
  enum { StandaloneDeviceLockSecret };
  void setSecretStorageType(int) {}
  void setDeviceLockUnlockSemantic(int) {}
  void setAccessControlMode(int) {}
  void setEncryptionPluginName(int) {}
  void setSecret(Secret const & value) { name = value.name; content = value.data(); }
  void startRequest() override
  {
    ++writes;
    if (denyWrite) return complete(Result::PermissionsError);
    if (records.contains(name)) return complete(Result::SecretAlreadyExistsError);
    records[name] = content;
    complete(Result::NoError);
  }
  QByteArray content;
};
struct StoredSecretRequest : Request
{
  using Request::Request;
  void startRequest() override { complete(records.contains(name) ? Result::NoError : Result::InvalidSecretError); }
  Secret secret() const
  {
    Secret value({name, {}, 0});
    value.setData(records.value(name));
    return value;
  }
};
struct DeleteSecretRequest : Request
{
  using Request::Request;
  void startRequest() override
  {
    if (denyRemoval || name == protectedSlot) return complete(Result::PermissionsError);
    complete(records.remove(name) ? Result::NoError : Result::InvalidSecretError);
  }
};
}

QString TransitSettingsFile() { return "transit.ini"; }
struct TransitPlanner : QObject
{
  bool busy() const { return false; }
  void changed() {}
  void loadHereKey(bool);
  bool storeHereKey(QString const &);
  void forgetHereKey();
  void FinishCredential(QString const &);
  bool m_credentialBusy = false;
  QString m_hereKey, m_credentialMessage;
  Sailfish::Secrets::SecretManager * m_secretManager = nullptr;
};

@CREDENTIALS@

int main(int argc, char ** argv)
{
  QCoreApplication app(argc, argv);
  using namespace Sailfish::Secrets;
  records[HereSecretId(false).name] = "fixture_key_first";
  TransitPlanner planner;
  planner.loadHereKey(false);
  assert(planner.m_hereKey == "fixture_key_first");
  assert(!planner.storeHereKey("invalid"));
  assert(planner.storeHereKey("fixture_key_first") && writes == 0);
  denyWrite = true;
  assert(planner.storeHereKey("fixture_key_second"));
  assert(!planner.m_credentialBusy && records.size() == 1 && !HereSlot());
  denyWrite = false;
  records[HereSecretId(true).name] = "fixture_key_stale";
  assert(planner.storeHereKey("fixture_key_second"));
  assert(HereSlot() && records.size() == 1 && !records.contains(HereSecretId(false).name));
  TransitPlanner next;
  next.loadHereKey(false);
  assert(next.m_hereKey == "fixture_key_second");
  denyRemoval = true;
  assert(next.storeHereKey("fixture_key_third"));
  assert(!HereSlot() && records.size() == 2);
  next.forgetHereKey();
  assert(next.m_hereKey == "fixture_key_third" && records.size() == 2);
  denyRemoval = false;
  next.forgetHereKey();
  assert(next.m_hereKey.isEmpty() && records.isEmpty() && !next.m_credentialBusy);
  assert(next.storeHereKey("fixture_key_new"));
  QFile config(TransitSettingsFile());
  assert(config.open(QIODevice::ReadOnly) && !config.readAll().contains("fixture_key"));
  next.forgetHereKey();
  assert(records.isEmpty());

  // A stale inactive key can belong to the previous package. After Forget,
  // recover by filling the cleared slot and keep the active preference.
  bool const active = HereSlot();
  protectedSlot = HereSecretId(!active).name;
  records[protectedSlot] = "fixture_key_stale";
  next.forgetHereKey();
  assert(next.m_hereKey.isEmpty() && records.size() == 1);
  assert(next.storeHereKey("fixture_key_recovered"));
  assert(HereSlot() == active && records.value(protectedSlot) == "fixture_key_stale");
  TransitPlanner restarted;
  restarted.loadHereKey(false);
  assert(restarted.m_hereKey == "fixture_key_recovered");

  // If the active key has not loaded, a fallback still cannot overwrite it.
  TransitPlanner unloaded;
  assert(unloaded.storeHereKey("fixture_key_replacement"));
  assert(unloaded.m_hereKey.isEmpty() && !unloaded.m_credentialBusy);
  assert(unloaded.m_credentialMessage.contains(QString::number(Result::SecretAlreadyExistsError)));
  assert(records.value(HereSecretId(active).name) == "fixture_key_recovered");
  assert(records.value(protectedSlot) == "fixture_key_stale");
}
