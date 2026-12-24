#include "sailfish/review_api.hpp"
#include "sailfish/account_settings.hpp"

using sailfish::AccountSettings;

using namespace Sailfish::Secrets;
using namespace sailfish::review;

@SLOT@

struct NativeServices : QObject
{
  SecretManager m_secrets;
@METHODS@
};

int main(int argc, char ** argv)
{
  QCoreApplication app(argc, argv);
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, ".");
  app.setOrganizationName("review-credentials");
  app.setApplicationName("fixture");
  QString const legacy = "app.atlasfish.atlasfish.mangrove-session";
  QString const alternate = legacy + "-next";
  records[legacy] = "fixture-existing";
  records[alternate] = "fixture-stale";
  records["app.atlasfish.atlasfish.osm-token"] = "fixture-editor";
  NativeServices first;
  auto call = [](NativeServices & service, SecretOp op, int expected, QByteArray const & bytes = {}) {
    bool replied = false;
    QByteArray result;
    service.secret(op, bytes, [&](int error, QByteArray const & data) {
      assert(!replied && error == expected);
      replied = true;
      result = data;
    });
    assert(replied);
    return result;
  };
  assert(call(first, SecretOp::Read, 0) == "fixture-existing");
  denyWrite = true;
  auto const original = records;
  call(first, SecretOp::Store, Result::PermissionsError, "fixture-new");
  assert(records == original && !secretSlot());
  denyWrite = false;
  denyRemoval = true;
  call(first, SecretOp::Store, Result::PermissionsError, "fixture-new");
  assert(records == original && !secretSlot());
  denyRemoval = false;
  int const before = writes;
  call(first, SecretOp::Store, 0, "fixture-new");
  assert(writes == before + 2 && secretSlot() && !records.contains(legacy));
  NativeServices afterRestart;
  AccountSettings().setValue(kSecretSlot, false);
  call(afterRestart, SecretOp::ReadQuiet, kSecretNotFound);
  AccountSettings().remove(kSecretSlot);
  assert(call(afterRestart, SecretOp::ReadQuiet, 0) == "fixture-new");
  assert(secretSlot() && records.size() == 2);
  assert(call(afterRestart, SecretOp::Read, 0) == "fixture-new");
  denyRemoval = true;
  call(afterRestart, SecretOp::Store, 0, "fixture-newer");
  assert(!secretSlot() && records.contains(alternate));
  assert(call(afterRestart, SecretOp::Read, 0) == "fixture-newer");
  call(afterRestart, SecretOp::Remove, Result::PermissionsError);
  denyRemoval = false;
  protectedSlot = alternate;
  AccountSettings().remove(kSecretSlot);
  call(afterRestart, SecretOp::Remove, 0);
  assert(AccountSettings().contains(kSecretSlot) && !secretSlot());
  assert(!records.contains(legacy) && records.value(alternate) == "fixture-new");
  NativeServices afterLogout;
  call(afterLogout, SecretOp::ReadQuiet, kSecretNotFound);
  call(afterLogout, SecretOp::Store, 0, "fixture-recovered");
  assert(!secretSlot() && call(afterLogout, SecretOp::Read, 0) == "fixture-recovered");
  call(afterLogout, SecretOp::Store, Result::PermissionsError, "fixture-replacement");
  assert(call(afterLogout, SecretOp::Read, 0) == "fixture-recovered");
  protectedSlot.clear();
  call(afterRestart, SecretOp::Remove, 0);
  call(afterRestart, SecretOp::Remove, 0);
  assert(records.size() == 1 && records.value("app.atlasfish.atlasfish.osm-token") == "fixture-editor");
  QFile config(AccountSettings().fileName());
  assert(config.open(QIODevice::ReadOnly) && !config.readAll().contains("fixture-new"));
}
