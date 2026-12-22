#include "sailfish/indoor_positioning.hpp"
#include "sailfish/position_monitor.hpp"
#include "sailfish/location_policy.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <cassert>
#include <cmath>

using namespace sailfish;

int main(int argc, char ** argv)
{
  QCoreApplication app(argc, argv);
  auto const allowed = radio::Policy::Read("[location]\nenabled=true\nallowed_data_sources\\cell_data=false\n");
  assert(allowed.wifi && allowed.motion && !allowed.cell);
  auto const disabled = radio::Policy::Read("[location]\nenabled=false\n[other]\nenabled=true");
  assert(!disabled.wifi && !disabled.cell && !disabled.motion);
  auto const offline = radio::Policy::Read("[location]\nenabled=true\nallowed_data_sources\\online=false");
  assert(!offline.wifi && !offline.cell);
  assert(!radio::Policy::Read("").wifi);
  assert(!radio::Policy::Read("[location]\nenabled=true\nallowed_data_sources\\wlan_data=false").wifi);

  auto wifi = [](QString mac, QString name = "test") {
    return QVariantMap{{"Type", "wifi"}, {"BSSID", mac}, {"Name", name}, {"Strength", 51}};
  };
  auto const aps = radio::AccessPoints({wifi("00:11:22:33:44:55"), wifi("00:11:22:33:44:55"),
      wifi("08:11:22:33:44:55"), wifi("00:00:00:00:00:00"), wifi("01:11:22:33:44:55"),
      wifi("02:11:22:33:44:55"), wifi("00:11:22:33:44:56", "local_nomap"), wifi("short")});
  assert(aps.size() == 2);
  assert(radio::Request(radio::System, aps, {}).isEmpty());
  assert(radio::Request(radio::Beacon, {aps.first()}, {}).isEmpty());
  QVariantMap reg{{"Status", "registered"}, {"Technology", "lte"}, {"MobileCountryCode", "001"},
                  {"MobileNetworkCode", "01"}, {"CellId", 9988}, {"LocationAreaCode", 72}};
  auto const cell = radio::Cell::From(reg);
  assert(cell.cid == 9988);
  reg["Status"] = "denied";
  assert(!radio::Cell::From(reg).cid);
  reg["Status"] = "roaming";
  reg["Technology"] = "nr";
  assert(!radio::Cell::From(reg).cid);
  auto const body = radio::Request(radio::Here, aps, cell);
  assert(!body.contains("test") && !body.contains("Strength") && !body.contains("rss") && !body.contains("apiKey"));
  auto const here = QJsonDocument::fromJson(body).object();
  assert(here.value("wlan").toArray().size() == 2);
  assert(here.value("lte").toArray().at(0).toObject().value("mnc").toString() == "01");
  auto const beacon = QJsonDocument::fromJson(radio::Request(radio::Beacon, aps, cell)).object();
  assert(!beacon.value("considerIp").toBool(true));
  assert(!beacon.value("fallbacks").toObject().value("ipf").toBool(true));
  assert(beacon.value("wifiAccessPoints").toArray().size() == 2);
  assert(beacon.value("cellTowers").toArray().size() == 1);
  auto const fix = radio::Result::Parse(radio::Here, R"({"location":{"lat":50,"lng":0,"accuracy":24}})");
  assert(fix.latitude == 50 && fix.radius == 24);
  assert(radio::Result::Parse(radio::Beacon, R"({"location":{"lat":50,"lng":0},"accuracy":241})").radius == 241);
  for (auto bad : {"", "{}", R"({"location":{"lat":50,"lng":1},"accuracy":0})",
                   R"({"location":{"lat":121,"lng":9},"accuracy":5})",
                   R"({"location":{"lat":50,"lng":1},"accuracy":5,"fallback":"ipf"})",
                   R"({"location":{"lat":50,"lng":1},"accuracy":"5"})"})
    assert(!radio::Result::Parse(radio::Beacon, bad).radius);
  IndoorPositioning service;
  assert(service.Provider() == 0);
  service.Configure(1, {});
  service.SetActive(true);
  service.SetActive(false); // queued radio lookup must not survive stop
  app.processEvents();
  assert(service.Status().value("requests").toInt() == 0);
  service.Configure(2, {});
  service.SetActive(true);
  app.processEvents();
  assert(service.Status().value("requests").toInt() == 0);
  service.SetActive(false);

  MotionWindow motion;
  for (int t = 0; t <= 3000; t += 200)
    motion.Sample(0, 0, 9.81, t);
  assert(motion.Quiet(3000) && !motion.Quiet(5000));
  motion.Sample(0, 1, 10.1, 3200);
  assert(!motion.Quiet(3200));

  PositionMonitor monitor;
  auto const start = QDateTime::currentMSecsSinceEpoch();
  monitor.Begin(start);
  // One repeated neighbourhood estimate can never be a fresh guidance fix.
  for (int i = 0; i < 23; ++i)
    monitor.Accepted("Network", 50, 0, start - 48200, 241, start + i * 1000);
  assert(!monitor.Status().value("count").toInt());
  assert(monitor.Status().value("first").toLongLong() < 0);
  assert(monitor.Refines(start + 1000, 24, start + 5000, 241, start + 6000));
  assert(!monitor.Refines(start + 1000, 24, start + 5000, 241, start + 21000));
  assert(!monitor.Refines(start + 1000, 101, start + 5000, 241, start + 6000));
  monitor.Accepted("HERE API", 50, 0, start + 1000, 24, start + 6000);
  monitor.Accepted("GeoClue", 50, 0, start + 1000, 24, start + 7000);
  assert(monitor.Status().value("count").toInt() == 1);
  assert(monitor.Status().value("first").toLongLong() == 6000);
  assert(monitor.Status().value("firstSource").toString() == "HERE API");
  assert(!monitor.Refines(start + 1000, 24, start + 5000, 241, start + 6000));
  assert(monitor.KeepCurrent(50, 0, start + 2000, 90, -1, start + 7100));
  assert(!monitor.KeepCurrent(50, 0, start + 2000, 90, 8, start + 7100));
  assert(!monitor.Status().contains("lat") && !monitor.Status().contains("lon"));
  monitor.End();
  assert(!monitor.Compare(true));
  assert(!monitor.Status().value("comparison").toBool());
  static_assert(positioning::kGuidanceAccuracyM == 100 && positioning::kGuidanceAgeMs == 20000);
}
