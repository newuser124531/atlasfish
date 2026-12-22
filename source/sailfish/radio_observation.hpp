// Copyright AtlasFish contributors (2026).
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QVariantMap>
#include <algorithm>
#include <cmath>

namespace sailfish::radio
{
enum Provider { System = 0, Beacon = 1, Here = 2 };

struct Policy
{
  bool wifi = false;
  bool cell = false;
  bool motion = false;

  // Sailfish uses GLib key files, including literal backslashes in keys.
  static Policy Read(QByteArray const & bytes)
  {
    QMap<QByteArray, bool> flags;
    bool location = false;
    for (auto line : bytes.split('\n'))
    {
      line = line.trimmed();
      if (line.startsWith('['))
        location = line == "[location]";
      int const eq = line.indexOf('=');
      if (!location || eq <= 0 || line.startsWith('#'))
        continue;
      auto const key = line.left(eq).trimmed().replace('\\', '/');
      auto const value = line.mid(eq + 1).trimmed();
      flags[key] = value == "true" || value == "1";
    }
    if (!flags.value("enabled"))
      return {};
    bool const online = flags.value("allowed_data_sources/online", true);
    return {online && flags.value("allowed_data_sources/wlan_data", true),
            online && flags.value("allowed_data_sources/cell_data", true),
            flags.value("allowed_data_sources/device_sensors", true)};
  }
};

struct Cell
{
  QString mcc, mnc;
  uint cid = 0, lac = 0;
  static Cell From(QVariantMap const & p)
  {
    auto const status = p.value("Status").toString();
    if ((status != "registered" && status != "roaming") || p.value("Technology").toString() != "lte")
      return {};
    Cell cell{p.value("MobileCountryCode").toString(), p.value("MobileNetworkCode").toString(),
              p.value("CellId").toUInt(), p.value("LocationAreaCode").toUInt()};
    if (!QRegularExpression("^[0-9]{3}$").match(cell.mcc).hasMatch() ||
        !QRegularExpression("^[0-9]{2,3}$").match(cell.mnc).hasMatch() ||
        !cell.mcc.toInt() || !cell.cid || cell.cid >= 0x0fffffff || cell.lac >= 65535)
      return {};
    return cell;
  }
};

inline QStringList AccessPoints(QList<QVariantMap> const & services)
{
  static QRegularExpression const format("^[0-9A-F]{2}(:[0-9A-F]{2}){5}$");
  QSet<QString> seen;
  QStringList macs;
  for (auto const & p : services)
  {
    auto const mac = p.value("BSSID").toString().toUpper();
    auto const ssid = p.value("Name").toString();
    auto const strength = p.value("Strength").toInt();
    if (p.value("Type").toString() != "wifi" || p.value("Hidden").toBool() ||
        ssid.isEmpty() || ssid.endsWith("_nomap", Qt::CaseInsensitive) ||
        strength < 1 || strength > 100 || !format.match(mac).hasMatch() ||
        mac == "00:00:00:00:00:00" || (mac.left(2).toUInt(nullptr, 16) & 3) || seen.contains(mac))
      continue;
    seen.insert(mac);
    macs.append(mac);
    if (macs.size() == 16)
      break;
  }
  return macs;
}

inline QByteArray Request(Provider service, QStringList const & macs, Cell const & cell)
{
  bool const here = service == Here;
  QJsonObject data;
  // ConnMan reports normalised strength, not dBm. Never manufacture an RSSI.
  if (macs.size() >= 2)
  {
    QJsonArray aps;
    for (auto const & mac : macs)
      aps.append(QJsonObject{{here ? "mac" : "macAddress", mac}});
    data.insert(here ? "wlan" : "wifiAccessPoints", aps);
  }
  if (cell.cid && (here || cell.lac))
  {
    if (here)
      data.insert("lte", QJsonArray{QJsonObject{{"mcc", cell.mcc}, {"mnc", cell.mnc}, {"cid", int(cell.cid)}}});
    else
      data.insert("cellTowers", QJsonArray{QJsonObject{{"radioType", "lte"}, {"mobileCountryCode", cell.mcc.toInt()},
          {"mobileNetworkCode", cell.mnc.toInt()}, {"locationAreaCode", int(cell.lac)}, {"cellId", int(cell.cid)}}});
  }
  if (service == System || data.isEmpty())
    return {};
  if (!here)
  {
    data.insert("considerIp", false);
    data.insert("fallbacks", QJsonObject{{"ipf", false}, {"lacf", false}});
  }
  return QJsonDocument(data).toJson(QJsonDocument::Compact);
}

struct Result
{
  double latitude = 0, longitude = 0, radius = 0;
  static Result Parse(Provider provider, QByteArray const & bytes)
  {
    auto const doc = QJsonDocument::fromJson(bytes).object();
    auto const point = doc.value("location").toObject();
    auto const lat = point.value("lat").toDouble(999);
    auto const lon = point.value("lng").toDouble(999);
    auto const radius = (provider == Here ? point : doc).value("accuracy").toDouble();
    if (doc.contains("fallback") || doc.contains("error") || !std::isfinite(lat) || !std::isfinite(lon) ||
        !std::isfinite(radius) || std::abs(lat) > 90 || std::abs(lon) > 180 || (lat == 0 && lon == 0) ||
        radius <= 0 || radius > 10000)
      return {};
    return {lat, lon, radius};
  }
};
}  // namespace sailfish::radio
