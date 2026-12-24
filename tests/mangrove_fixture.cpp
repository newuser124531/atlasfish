#include "sailfish/review_controller.hpp"
#include "sailfish/account_settings.hpp"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTemporaryDir>
#include <cassert>
using namespace sailfish;
using namespace sailfish::review;
namespace
{
QString const sub = "geo:41.000000,2.0?q=Caf%C3%A9%20Blue&u=10";
QString const other = "geo:41.001,2.0?q=Cafe%20Blue&u=10";
QString const alice = "did:plc:alice";
QString const bob = "did:plc:bob";
QString const sig(86, 'a'), editSig(86, 'b');
void spin(int ms = 380)
{
  QEventLoop loop;
  QTimer::singleShot(ms, &loop, &QEventLoop::quit);
  loop.exec();
}

void snapshotStorage()
{
  QTemporaryDir directory;
  assert(directory.isValid());
  QDir files(directory.path());
  QFile legacy(files.filePath("cache.json"));
  assert(legacy.open(QIODevice::WriteOnly));
  legacy.write(QJsonDocument(QJsonObject{{sub, QJsonObject{{"time",100},{"rows",QJsonArray{}}}}}).toJson());
  legacy.close();
  auto const shards = [&] { return files.entryList({"snapshot-*.json"}, QDir::Files); };
  {
    Store store(directory.path());
    assert(Store::fresh(store.snapshot(sub), 101));
    assert(store.save({{"subject",sub},{"opinion","private draft"}}));
    assert(store.replace(other, {}, 200));
    assert(!legacy.exists() && shards().size() == 2);
    auto kept = shards();
    assert(store.replace(other, {QVariantMap{{"stars",5}}}, 201));
    int common = 0;
    for (auto const & name : shards()) common += kept.contains(name);
    assert(shards().size() == 2 && common == 1);

    // Refuse to replace an unreadable index while preserving the previous committed data files.
    kept = shards();
    assert(files.rename("snapshots.json", "previous.json"));
    assert(files.mkdir("snapshots.json"));
    assert(!store.replace(other, {}, 202));
    assert(store.snapshot(other).value("time").toInt() == 201 && kept == shards());
    assert(files.rmdir("snapshots.json"));
    assert(files.rename("previous.json", "snapshots.json"));
  }
  {
    Store restored(directory.path());
    assert(restored.snapshot(sub).value("time").toInt() == 100);
    assert(restored.snapshot(other).value("time").toInt() == 201);
    for (int i = 0; i < 96; ++i)
      assert(restored.replace("geo:41,2?q=Fixture%20" + QString::number(i), {}, 300 + i));
    assert(restored.snapshot(sub).isEmpty() && restored.snapshot(other).isEmpty() && shards().size() == 96);
    assert(restored.clear() && shards().isEmpty());
  }
  Store cleared(directory.path());
  assert(cleared.snapshot(sub).isEmpty() && cleared.draft(sub).value("opinion").toString() == "private draft");
}
QJsonObject makeRow(QString const & place, QString const & id, QString const & action = {})
{
  QJsonObject p{{"sub",action.isEmpty() ? place : "urn:maresi:" + sig},{"rating",75},{"iat",1000}};
  if (!action.isEmpty()) {p["action"]=action; p["iat"]=2000; p["rating"]=100;}
  return {{"did",alice},{"payload",p},{"original_sub",place},{"signature",id}};
}
QByteArray response(QJsonArray const & list, QJsonObject const & issuers = {})
{
  return QJsonDocument(QJsonObject{{"reviews",list},{"issuers",issuers}}).toJson();
}
struct Service : Services
{
  QString state, user = alice;
  QByteArray vault, reviewQuery;
  int posts = 0, signs = 0, reads = 0, responseCode = 200, signCode = 200;
  bool hold = false, connected = true, holdExchange = false, storeOK = true, removeOK = true;
  int exchanges = 0, revokes = 0, accountChecks = 0, exchangeCode = 200, accountCode = 200, readError = 0;
  Reply exchangeReply;
  QByteArray exchangeResult = R"({"did":"did:plc:alice","session_token":"fixture","reviewer_id":"871fe1a8-a229-4306-815a-68688e8c9881"})";
  int cancelled = 0, quietReads = 0;
  bool online() const override { return connected; }
  void cancelRead() override { ++cancelled; }
  void setOnline(bool value) { connected = value; networkChanged(); }
  Reply held, submitReply;
  bool holdSubmit = false;
  QJsonArray rows;
  QJsonObject payload, issuers;
  bool launch(QString const & value) override { state = value; return true; }
  void secret(SecretOp op, QByteArray const & bytes, SecretReply done) override
  {
    if (op == SecretOp::ReadQuiet) ++quietReads;
    if ((op == SecretOp::Read || op == SecretOp::ReadQuiet) && readError) return done(readError, {});
    if (op == SecretOp::Store && !storeOK) return done(42, {});
    if (op == SecretOp::Remove && !removeOK) return done(42, {});
    if (op == SecretOp::Store) vault = bytes;
    if (op == SecretOp::Remove) vault.clear();
    done(0, vault);
  }
  void request(Call call, QByteArray const & bytes, Reply done) override
  {
    auto const obj = QJsonDocument::fromJson(bytes).object();
    switch (call)
    {
    case Call::Reviews:
      ++reads;
      reviewQuery = bytes;
      assert(!bytes.contains("session_token"));
      if (hold) {held = done; return;}
      if (bytes.contains("offset=50")) return done(200,response({}));
      return done(200,response(rows,issuers));
    case Call::Exchange:
      ++exchanges;
      assert(obj.size() == 2 && obj.value("id_token") == "header.body.signature");
      assert(obj.value("client_id") == "34505a6a-69ea-4c3b-9d7b-f694983231b0");
      if (holdExchange) { exchangeReply = done; return; }
      return done(exchangeCode, exchangeResult);
    case Call::Account:
      ++accountChecks;
      if (accountCode != 200) return done(accountCode, {});
      assert(obj.value("session_token") == "fixture");
      return done(200,QJsonDocument(QJsonObject{{"did",user},{"account_name","private"},
                                                {"public_key","fixture signer key"}}).toJson());
    case Call::Sign:
    {
      ++signs;
      payload = obj.value("review").toObject();
      assert(!bytes.contains("private"));
      auto s = payload.contains("action") ? editSig : sig;
      return done(signCode,QJsonDocument(QJsonObject{{"signature",s},{"did",user},{"jwt","a.b."+s}}).toJson());
    }
    case Call::Submit:
      assert(bytes.startsWith("a.b."));
      ++posts;
      if (holdSubmit) { submitReply = done; return; }
      return done(responseCode,{});
    case Call::Revoke: ++revokes; return done(204,{});
    }
  }
  QString callback() const
  {
    return "atlasfish://oauth2/mangrove/callback#session_token=fixture&did=" + user + "&state=" + state;
  }
};
}
// Only the fake signer sees this input. No ID or access token may reach disk.

void migrateAccountSettings(QString const & configRoot)
{
  QSettings legacy;
  legacy.setValue("osm/secretSlot", true);
  legacy.setValue("osm/signedOut", true);
  legacy.setValue("reviews/session", true);
  legacy.setValue("reviews/secretSlot", true);
  legacy.setValue("unrelated", "example");
  legacy.sync();
  assert(legacy.status() == QSettings::NoError);

  {
    auto current = AccountSettings();
    assert(current.fileName() == configRoot + "/test/reviews/accounts.conf");
    assert(current.fileName() != legacy.fileName());
    current.setValue("reviews/session", false);
    current.sync();
    assert(current.status() == QSettings::NoError);
  }
  MigrateAccountSettings();
  auto current = AccountSettings();
  assert(current.value("osm/secretSlot").toBool());
  assert(current.value("osm/signedOut").toBool());
  assert(current.value("reviews/secretSlot").toBool());
  assert(current.contains("reviews/session") && !current.value("reviews/session").toBool());
  assert(!current.contains("unrelated"));
  assert(QFile::exists(current.fileName()));
  current.remove("osm/secretSlot");
  current.sync();
  MigrateAccountSettings();
  assert(!AccountSettings().contains("osm/secretSlot"));
  current.clear();
  current.sync();
  legacy.clear();
}

void linkedSessions(QString const & directory)
{
  QString const id = "header.body.signature";
  QByteArray stored;
  {
    Service * net = new Service;
    ReviewController c(net, directory);
    c.exchange(id, "editor-a");
    assert(net->exchanges == 0 && c.beginLink());
    c.callback("atlasfish://oauth2/mangrove/callback#did=did:plc:alice&session_token=fixture");
    assert(c.waiting() && !net->accountChecks);
    c.cancel();
    c.exchange(id, "editor-a");
    assert(!net->exchanges && !c.waiting());
    net->setOnline(false);
    assert(!c.beginLink());
    net->setOnline(true);
    assert(c.beginLink());
    c.exchange("opaque-access", "editor-a");
    assert(!net->exchanges && !c.busy() && !c.waiting());
    assert(c.beginLink());
    assert(c.message() == "cmf_link_wait_browser");
    net->setOnline(false);
    assert(c.waiting());
    net->setOnline(true);
    assert(c.editorCallbackAccepted());
    assert(c.message() == "cmf_link_verifying" && !c.editorCallbackAccepted());
    c.exchange(id, "editor-a");
    assert(c.busy() && !net->accountChecks && net->vault.isEmpty());
    c.editorReady("editor-a");
    assert(c.did() == alice && c.linked() && !c.busy() && !c.beginLink());
    assert(net->accountChecks == 1 && net->posts == 0 && net->signs == 0);
    stored = net->vault;
    assert(stored.contains("editor-a") && !stored.contains("header.body"));
    for (auto const & key : AccountSettings().allKeys())
      assert(!AccountSettings().value(key).toString().contains("fixture"));
  }
  AccountSettings().remove("reviews/session");
  AccountSettings().remove("reviews/linked");
  {
    auto * net = new Service;
    net->vault = stored;
    net->connected = false;
    ReviewController c(net, directory);
    c.editorReady("editor-a");
    assert(c.resumeSaved(false) && c.locked() && c.linked());
    assert(net->quietReads == 1 && net->accountChecks == 0);
    net->accountCode = 503;
    net->setOnline(true);
    assert(net->accountChecks == 1 && c.did().isEmpty() && c.locked());
    assert(AccountSettings().value("reviews/session").toBool());
    assert(AccountSettings().value("reviews/linked").toBool());
    net->accountCode = 200;
    QEventLoop events;
    QObject::connect(&c, &ReviewController::changed, &events, [&] {
      if (!c.did().isEmpty()) events.quit();
    });
    QTimer::singleShot(6500, &events, &QEventLoop::quit);
    events.exec();
    assert(c.did() == alice && c.linked() && !c.locked());
    assert(net->accountChecks == 2 && net->exchanges == 0 && net->state.isEmpty());
    assert(net->vault == stored && net->posts == 0 && net->signs == 0);
  }
  AccountSettings().remove("reviews/session");
  AccountSettings().remove("reviews/linked");
  for (auto const & editor : {QStringLiteral("editor-b"), QStringLiteral("editor-a")})
  {
    auto * net = new Service;
    net->vault = stored;
    ReviewController c(net, directory);
    assert(!c.locked() && !c.linked());
    c.editorReady(editor);
    assert(c.resumeSaved(false) && net->quietReads == 1);
    assert(net->exchanges == 0 && net->state.isEmpty() && net->vault == stored);
    if (editor == "editor-a")
    {
      assert(c.linked() && c.did() == alice && net->accountChecks == 1);
      assert(AccountSettings().value("reviews/linked").toBool());
      assert(AccountSettings().value("reviews/session").toBool());
    }
    else
    {
      assert(!c.linked() && c.did().isEmpty() && net->accountChecks == 0);
    }
  }
  {
    auto * net = new Service;
    net->vault = stored;
    AccountSettings().setValue("reviews/forget", true);
    ReviewController c(net, directory);
    c.editorReady("editor-a");
    assert(!c.resumeSaved(false) && net->quietReads == 0 && net->accountChecks == 0);
    AccountSettings().remove("reviews/forget");
  }
  {
    auto * net = new Service;
    net->vault = R"({"did":"did:plc:alice","token":"fixture"})";
    AccountSettings().remove("reviews/session");
    AccountSettings().remove("reviews/linked");
    ReviewController c(net, directory);
    c.editorReady("editor-a");
    assert(c.resumeSaved(false));
    assert(!c.linked() && c.did().isEmpty() && net->accountChecks == 0);
    AccountSettings().setValue("reviews/session", true);
    AccountSettings().setValue("reviews/linked", true);
  }
  {
    Service * net = new Service;
    net->vault = stored;
    ReviewController c(net, directory);
    assert(c.locked() && c.linked());
    assert(!c.resumeSaved(false) && !net->accountChecks && !net->quietReads);
    c.editorReady("editor-a");
    assert(c.resumeSaved(false));
    assert(!c.locked() && c.linked() && c.did() == alice && net->quietReads == 1 && net->state.isEmpty());
    assert(!c.beginLink(true));
    c.editorReady({});
    assert(c.beginLink(true));
    c.exchange(id, "editor-renewed");
    c.editorReady("editor-renewed");
    assert(c.linked() && c.did() == alice && net->vault.contains("editor-renewed"));
    assert(c.beginEditorLogout());
    c.finishEditorLogout(false);
    assert(c.linked() && c.did() == alice);
    assert(c.beginEditorLogout());
    c.finishEditorLogout(true);
    assert(!c.linked() && c.did().isEmpty() && net->revokes == 1 && net->vault.isEmpty());
    c.editorReady("editor-b");
    assert(c.beginLink());
    c.exchange(id,"editor-b");
    assert(c.linked());
  }
  {
    Service * net = new Service;
    net->vault = stored;
    ReviewController c(net, directory);
    c.editorReady("editor-c");
    c.login();
    assert(c.did().isEmpty() && !c.locked() && net->vault.isEmpty() && !net->accountChecks);
    for (int code : {400,401,404,500,0})
    {
      net->exchangeCode = code;
      assert(c.beginLink());
      c.exchange(id,"editor-c");
      assert(!c.busy() && !c.waiting() && c.did().isEmpty() && !c.message().isEmpty());
    }
    net->exchangeCode = 200;
    net->user = bob;
    assert(c.beginLink());
    c.exchange(id,"editor-c");
    assert(!c.linked() && net->vault.isEmpty() && net->revokes==1);
    net->user = alice;
    net->storeOK = false;
    assert(c.beginLink());
    c.exchange(id,"editor-c");
    assert(!c.linked() && net->vault.isEmpty() && net->revokes==2);
    assert(c.message() == "cmf_link_storage" && c.storageError() == 42);
    net->storeOK = true;
    net->accountCode = 401;
    assert(c.beginLink());
    c.exchange(id,"editor-c");
    assert(!c.linked() && !c.locked() && c.did().isEmpty());
    assert(c.message() == "cmf_link_rejected" && !c.storageError());
    net->accountCode = 200;
    net->holdExchange = true;
    c.editorReady({});
    assert(c.beginLink());
    c.exchange(id,"editor-c");
    c.editorReady({}); // The editor secret failed to save.
    assert(!c.busy() && c.did().isEmpty());
    net->exchangeReply(200, net->exchangeResult);
    assert(!c.linked() && net->revokes == 3);
    net->holdExchange = false;
    assert(c.beginLink());
    c.exchange(id, "editor-c");
    assert(c.busy());
    net->setOnline(false);
    c.editorReady("editor-c");
    assert(!c.busy() && !c.linked() && net->vault.isEmpty());
    net->setOnline(true);
    net->exchangeResult = R"({"did":"did:plc:alice","session_token":"fixture"})";
    assert(c.beginLink());
    c.exchange(id, "editor-c");
    assert(!c.busy() && !c.linked() && net->vault.isEmpty());
    c.login();
    c.callback(net->callback());
    assert(c.did() == alice && !c.linked());
    assert(c.beginEditorLogout());
    c.finishEditorLogout(true);
    assert(c.did() == alice && !c.linked()); // Independent login survives.
    net->removeOK = false;
    c.logout();
    assert(!c.locked() && c.did().isEmpty() && c.storageError() == 42 && !net->vault.isEmpty());
    assert(!c.resumeSaved(false));
    c.login();
    assert(c.waiting());
    c.callback(net->callback());
    assert(!c.locked() && c.did() == alice && !AccountSettings().value("reviews/forget").toBool());
    net->removeOK = true;
    c.logout();
    assert(!c.locked() && !c.busy() && !net->posts && !net->signs);
  }
  AccountSettings().clear();
  AccountSettings().setValue("reviews/session", true);
  {
    auto * net = new Service;
    net->vault = R"({"did":"did:plc:alice","token":"fixture"})";
    ReviewController c(net, directory);
    QCoreApplication::processEvents();
    assert(c.did() == alice && !c.linked() && net->quietReads == 1 && net->accountChecks == 1);
  }
  {
    auto * net = new Service;
    net->readError = 10;
    ReviewController c(net, directory);
    QCoreApplication::processEvents();
    assert(c.locked() && c.message() == "rv_unlock" && c.storageError() == 10);
  }
  {
    auto * net = new Service;
    net->vault = R"({"did":"did:plc:alice","token":"fixture"})";
    net->accountCode = 401;
    net->removeOK = false;
    ReviewController c(net, directory);
    QCoreApplication::processEvents();
    assert(!c.locked() && c.did().isEmpty() && c.storageError() == 42);
    assert(AccountSettings().value("reviews/forget").toBool() && !net->vault.isEmpty());
    auto * after = new Service;
    after->vault = net->vault;
    ReviewController restarted(after, directory);
    QCoreApplication::processEvents();
    assert(!restarted.locked() && !after->quietReads && !after->accountChecks);
  }
  AccountSettings().clear();
}
int main(int argc, char **argv)
{
  QCoreApplication a(argc,argv);
  QTemporaryDir dir;
  assert(dir.isValid());
  QCoreApplication::setOrganizationName("test");
  QCoreApplication::setApplicationName("reviews");
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
  qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
  migrateAccountSettings(dir.path());
  snapshotStorage();
  linkedSessions(dir.path() + "/linked");
  auto const place = parse(sub);
  assert(place.valid() && place.name == QString::fromUtf8("Café Blue"));
  assert(!parse("geo:41,2?u=50").valid());
  assert(parse("geo:41,2?q=Tea+%2B+Cake&u=2").name=="Tea + Cake");
  assert(!matches(place,parse(other)));
  assert(!matches(place,parse("geo:41,2?q=Cafe%20Blues&u=10")));
  assert(matches(place,parse("geo:41.00001,2?q=Cafe%20Blue&u=10")));
  auto original=makeRow(sub,sig);
  auto edit=makeRow(sub,editSig,"edit");
  auto removal=makeRow(sub,QString(86,'c'),"delete");
  QVariantMap versions;
  int n=0;
  assert(!appendPage("{}",sub,{},versions,n));
  assert(!appendPage(response({QJsonObject{}}),sub,{},versions,n));
  assert(appendPage(response({original,original,makeRow(other,editSig)}),sub,{},versions,n));
  assert(versions.size()==1 && summary(newest(versions)).stars==4);
  assert(appendPage(response({makeRow("geo:41,2?u=50",editSig)}),sub,{},versions,n));
  assert(versions.size()==1);
  assert(appendPage(response({edit,original}),sub,{},versions,n));
  assert(summary(newest(versions)).stars==5 && newest(versions).size()==1);
  assert(appendPage(response({removal}),sub,{},versions,n) && newest(versions).isEmpty());
  assert(!appendPage(response({original}),{},bob,versions,n));
  assert(!accepts(3.99,4) && accepts(4,4) && !accepts(0,2) && accepts(0,0));
  for(int stars=1; stars<=5; ++stars)
  {
    auto row = original;
    auto p = row.value("payload").toObject();
    p["rating"]=(stars-1)*25;
    row["payload"]=p;
    versions.clear();
    assert(appendPage(response({row}),sub,{},versions,n));
    assert(summary(newest(versions)).stars==stars);
  }
  {
    Store storage(dir.path());
    assert(storage.replace(sub,newest(versions),10));
    assert(storage.fresh(storage.snapshot(sub),909));
    assert(!storage.fresh(storage.snapshot(sub),910));
    assert(!storage.fresh(storage.snapshot(sub),9));
    assert(storage.save({{"subject",sub},{"opinion","first"}}));
    assert(storage.save({{"subject",other},{"opinion","second"}}));
    assert(storage.clear());
  }
  {
    QTemporaryDir temp;
    Service * net = new Service;
    net->connected = false;
    net->rows = {original};
    AccountSettings().setValue("reviews/automatic", false); // The retired preference no longer suppresses online reviews.
    ReviewController test(net, temp.path());
    int changes = 0;
    QObject::connect(&test, &ReviewController::ratingsChanged, [&] { ++changes; });
    assert(!test.online());
    test.select(sub,place.name,{QVariantMap{{"stars",3.0}}});
    test.refresh();
    test.login();
    spin(430);
    assert(!test.loading() && net->reads==0 && test.message().isEmpty() && !test.waiting());
    assert(test.sourceKey()=="rv_map" && test.stars()==3);
    net->setOnline(true);
    spin(430);
    assert(net->reads==1 && test.sourceKey()=="rv_live" && test.stars()==4 && changes==1);
    test.refresh();
    spin(430);
    assert(net->reads==2 && changes==1);
    net->setOnline(false);
    assert(test.sourceKey()=="rv_cached" && test.stars()==4 && !test.online());
    net->setOnline(true);
    spin(430);
    assert(net->reads==2); // fresh snapshot
    net->hold=true;
    test.select(other,"Cafe Blue",{});
    spin(430);
    assert(test.loading());
    net->setOnline(false);
    assert(net->cancelled==1 && !test.loading());
    net->held(200,response({makeRow(other,sig)}));
    assert(test.rows().isEmpty() && changes==1);
    net->setOnline(true);
    spin(430);
    assert(net->reads==4 && test.loading());
    net->held(0,{});
    assert(!test.loading() && test.message().isEmpty() && test.sourceKey()=="rv_map");
    net->setOnline(false);
    spin(430);
    assert(net->reads==4 && !test.online());
  }
  Service * s=new Service;
  s->connected = false;
  ReviewController c(s, dir.path());
  assert(c.drafts().size()==2 && c.editor(sub)["opinion"]=="first");
  c.discard(other);
  c.select(sub,place.name,{QVariantMap{{"stars",3.0}}});
  c.refresh();
  assert(c.stars()==3 && s->reads==0 && !c.online());
  assert(!c.save("geo:1,2?q=Private&u=10",5,"",""));
  assert(c.save(sub,4,"<a>plain</a>",""));
  s->hold=true;
  s->setOnline(true);
  spin(430);
  assert(c.loading());
  c.select(other,"Cafe Blue",{});
  s->held(200,response({original}));
  assert(c.rows().isEmpty());
  s->hold=false;
  c.select(sub,place.name,{QVariantMap{{"stars",3.0}}});
  c.publish(sub);
  assert(c.message()=="rv_login" && !c.waiting());
  c.login();
  assert(c.waiting());
  c.callback(s->callback()+"bad");
  assert(c.waiting());
  c.cancel();
  c.callback(s->callback());
  assert(c.did().isEmpty() && !c.drafts().isEmpty());
  c.login();
  s->setOnline(false);
  assert(c.waiting() && s->accountChecks == 0);
  s->setOnline(true);
  c.callback(s->callback());
  assert(c.did()==alice && s->posts==0 && !s->vault.isEmpty());
  s->holdSubmit=true;
  c.publish(sub);
  c.publish(sub);
  spin();
  assert(s->submitReply && c.busy());
  s->holdSubmit=false;
  s->submitReply(500,{});
  assert(s->posts==1 && !c.drafts().isEmpty());
  s->responseCode=200;
  c.publish(sub);
  spin();
  assert(c.drafts().isEmpty() && c.stars()==4 && s->payload.value("rating").toInt()==75);
  assert(c.published().size()==1 && c.reviewed());
  c.publish(sub);
  assert(s->posts==2);
  c.refresh();
  spin();
  assert(c.stars()==4 && c.rows().size()==1);
  c.refreshMine();
  spin();
  assert(c.published().size()==1);
  assert(s->reviewQuery.startsWith("did=did%3Aplc%3Aalice&issuers=true"));
  // Pending confirmation survives a restart, then eventually yields to later edits.
  Store checked(dir.path());
  auto stamp = checked.snapshot(sub)["time"].toLongLong();
  assert(checked.awaiting(sub,{},stamp+60) && !checked.awaiting(sub,{},stamp+86400));
  auto external = makeRow(sub, QString(86, 'd'));
  auto p = external.value("payload").toObject();
  p["client_id"] = "https://mangrove.reviews";
  p["opinion"] = "From the web";
  external["payload"] = p;
  external["kid"] = "fixture signer key";
  auto legacy = makeRow(other, QString(86, 'e'));
  legacy["did"] = bob;
  legacy["kid"] = "fixture linked key";
  s->issuers = {{"fixture linked key",QJsonObject{{"did",alice}}}};
  s->rows = {original, external, legacy, makeRow("geo:41,2",QString(86,'f')),
             makeRow("https://example.net/reviewed",QString(86,'g'))};
  c.refreshMine();
  spin();
  assert(c.published().size() == 5);
  bool foundExternal = false, foundLegacy = false, foundWebsite = false, foundUnnamed = false;
  for (auto const & item : c.published())
  {
    auto const record = item.toMap();
    auto const root = record.value("root").toString();
    if (root == QString(86,'d'))
      foundExternal = c.canManage(record) && c.editor(sub, root).value("opinion") == "From the web";
    if (root == QString(86,'e'))
    {
      auto linked = record;
      linked["did"] = alice;
      foundLegacy = !c.canManage(record) && !c.canManage(linked);
    }
    if (root == QString(86,'f')) foundUnnamed = !record.value("mappable").toBool() && !c.canManage(record);
    if (root == QString(86,'g')) foundWebsite = !record.value("mappable").toBool() && !c.canManage(record);
  }
  assert(foundExternal && foundLegacy && foundWebsite && foundUnnamed);
  // Reviews only open an exact, named feature through the map's place opener.
  assert(!c.locate(sub));
  bool openedPlace = false;
  c.setPlaceOpener([&](Place const & item) { return openedPlace = item.name == place.name; });
  assert(!c.locate("geo:41,2") && !openedPlace);
  assert(c.locate(sub) && openedPlace);
  assert(c.save(sub,5,"Edited in AtlasFish","",QString(86,'d')));
  assert(c.drafts().front().toMap().value("root") == QString(86,'d'));
  c.discard(sub);
  int const before = s->signs;
  c.remove(other, QString(86,'e'));
  assert(!c.busy() && s->signs == before);
  s->rows = {original, external};
  c.remove(sub, QString(86,'d'));
  spin();
  assert(s->payload.value("sub").toString() == "urn:maresi:" + QString(86,'d'));
  s->issuers = {};
  s->rows = {original};
  c.refreshMine();
  spin();
  assert(c.published().size() == 1);
  s->rows={original};
  assert(c.save(sub,5,"changed","nick"));
  c.publish(sub);
  spin();
  assert(c.stars()==5 && s->payload.value("action")=="edit");
  assert(s->payload.value("sub").toString()=="urn:maresi:"+sig);
  s->rows={edit};
  c.remove(sub,sig);
  spin();
  assert(c.rows().isEmpty() && !c.reviewed() && c.published().isEmpty() && s->payload.value("action")=="delete");
  c.refreshMine();
  spin();
  assert(c.published().isEmpty()); // A stale edit must not undo the deletion.
  s->rows={};
  c.refresh();
  spin();
  for (int i=0;i<50;++i) s->rows.append(original);
  c.refreshMine();
  spin(800);
  assert(c.published().size()==1);
  c.save(sub,3,"draft for alice","");
  c.logout();
  assert(s->vault.isEmpty() && c.published().isEmpty());
  s->user=bob;
  c.login(); c.callback(s->callback());
  c.publish(sub);
  assert(c.message()=="rv_other" && c.drafts().size()==1);
  c.logout(); s->user=alice;
  c.login(); c.callback(s->callback());
  s->signCode=401;
  s->rows={original};
  c.publish(sub);
  spin();
  assert(c.did().isEmpty() && !c.drafts().isEmpty());
  c.clearCache();
  assert(c.message()=="rv_cleared" && c.ratings().isEmpty() && c.sourceKey()=="rv_map");
  assert(c.stars()==3 && c.drafts().size()==1);
}
