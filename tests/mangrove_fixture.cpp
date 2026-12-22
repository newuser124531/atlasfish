#include "sailfish/review_controller.hpp"
#include <QCoreApplication>
#include <QDateTime>
#include <QEventLoop>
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
QJsonObject makeRow(QString const & place, QString const & id, QString const & action = {})
{
  QJsonObject p{{"sub",action.isEmpty() ? place : "urn:maresi:" + sig},{"rating",75},{"iat",1000}};
  if (!action.isEmpty()) {p["action"]=action; p["iat"]=2000; p["rating"]=100;}
  return {{"did",alice},{"payload",p},{"original_sub",place},{"signature",id}};
}
QByteArray response(QJsonArray const & list)
{
  return QJsonDocument(QJsonObject{{"reviews",list}}).toJson();
}
struct Service : Services
{
  QString state, user = alice;
  QByteArray vault;
  int posts = 0, signs = 0, reads = 0, responseCode = 200, signCode = 200;
  bool hold = false, connected = true;
  int cancelled = 0;
  bool online() const override { return connected; }
  void cancelRead() override { ++cancelled; }
  void setOnline(bool value) { connected = value; networkChanged(); }
  Reply held;
  QJsonArray rows;
  QJsonObject payload;
  bool launch(QString const & value) override { state = value; return true; }
  void secret(SecretOp op, QByteArray const & bytes, SecretReply done) override
  {
    if (op == SecretOp::Store) vault = bytes;
    if (op == SecretOp::Remove) vault.clear();
    done(true, vault);
  }
  void request(Call call, QByteArray const & bytes, Reply done) override
  {
    auto const obj = QJsonDocument::fromJson(bytes).object();
    switch (call)
    {
    case Call::Reviews:
      ++reads;
      assert(!bytes.contains("session_token"));
      if (hold) {held = done; return;}
      if (bytes.contains("offset=50")) return done(200,response({}));
      return done(200,response(rows));
    case Call::Account:
      assert(obj.value("session_token") == "fixture");
      return done(200,QJsonDocument(QJsonObject{{"did",user},{"account_name","private"}}).toJson());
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
      return done(responseCode,{});
    case Call::Revoke: return done(204,{});
    }
  }
  QString callback() const
  {
    return "atlasfish://oauth2/mangrove/callback#session_token=fixture&did=" + user + "&state=" + state;
  }
};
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
    ReviewController test(net, temp.path());
    int changes = 0;
    QObject::connect(&test, &ReviewController::ratingsChanged, [&] { ++changes; });
    assert(test.automatic() && !test.online());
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
    assert(test.sourceKey()=="rv_cached" && test.stars()==4 && test.automatic());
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
    test.setAutomatic(false);
    net->setOnline(false);
    net->setOnline(true);
    spin(430);
    assert(net->reads==4 && !test.automatic());
  }
  Service * s=new Service;
  ReviewController c(s, dir.path());
  assert(c.drafts().size()==2 && c.editor(sub)["opinion"]=="first");
  c.discard(other);
  c.select(sub,place.name,{QVariantMap{{"stars",3.0}}});
  c.refresh();
  assert(c.stars()==3 && s->reads==0 && !c.automatic());
  assert(!c.save("geo:1,2?q=Private&u=10",5,"",""));
  assert(c.save(sub,4,"<a>plain</a>",""));
  s->hold=true;
  c.setAutomatic(true);
  spin(430);
  assert(c.loading());
  c.select(other,"Cafe Blue",{});
  s->held(200,response({original}));
  assert(c.rows().isEmpty());
  s->hold=false;
  c.select(sub,place.name,{QVariantMap{{"stars",3.0}}});
  c.publish(sub);
  assert(c.waiting());
  c.callback(s->callback()+"bad");
  assert(c.waiting());
  c.cancel();
  c.callback(s->callback());
  assert(c.did().isEmpty() && !c.drafts().isEmpty());
  c.login();
  c.callback(s->callback());
  assert(c.did()==alice && s->posts==0 && !s->vault.isEmpty());
  s->responseCode=500;
  c.publish(sub);
  c.publish(sub);
  spin();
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
  // Pending confirmation survives a restart, then eventually yields to later edits.
  Store checked(dir.path());
  auto stamp = checked.snapshot(sub)["time"].toLongLong();
  assert(checked.awaiting(sub,{},stamp+60) && !checked.awaiting(sub,{},stamp+86400));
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
