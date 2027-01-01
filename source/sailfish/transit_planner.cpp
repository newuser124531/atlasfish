#include "sailfish/install_paths.hpp"
#include "sailfish/transit_planner.hpp"
#include "sailfish/offline_storage.hpp"
#include <Secrets/storesecretrequest.h>
#include <Secrets/storedsecretrequest.h>
#include <Secrets/deletesecretrequest.h>
#include "sailfish/gtfs_archive.hpp"

#include <QDateTime>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QJsonArray>
#include <zlib.h>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QNetworkInterface>
#include <QRegularExpression>
#include <QSettings>
#include <QStringList>
#include <QSslSocket>
#include <QStandardPaths>
#include <QTimer>
#include <QTimeZone>
#include <QLocale>
#include <QUrl>
#include <QUrlQuery>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

namespace sailfish
{
namespace
{
constexpr int kMaxBody = 6 * 1024 * 1024;

QString TransitSettingsFile()
{
  QString const dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
  QDir().mkpath(dir);
  return dir + QStringLiteral("/transit.ini");
}

QString TransitText(QJsonObject const & obj, char const * key)
{
  auto text = obj.value(QLatin1String(key)).toString().left(300);
  return text.replace(QLatin1Char('<'), QChar(0x2039)).replace(QLatin1Char('>'), QChar(0x203a));
}

QDateTime TransitTime(QJsonValue const & value)
{
  if (value.isDouble())
  {
    double const ms = value.toDouble();
    if (std::isfinite(ms) && ms > 0 && ms < 4102444800000.0)
      return QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(ms), Qt::UTC);
    return {};
  }
  QString text = value.toString();
  auto result = QDateTime::fromString(text, Qt::ISODate);
  if (!result.isValid())
  {
    // Some older Qt versions reject fractional ISO-8601 seconds.
    static QRegularExpression const fraction(QStringLiteral("\\.[0-9]+(?=Z|[+-][0-9]{2}:[0-9]{2}$)"));
    text.remove(fraction);
    result = QDateTime::fromString(text, Qt::ISODate);
  }
  return result;
}

QString TransitTimeLabel(QDateTime const & dt)
{
  return dt.isValid() ? dt.toLocalTime().toString(QStringLiteral("dd MMM HH:mm")) : QString();
}

bool TransitCoordinate(double lat, double lon)
{
  return std::isfinite(lat) && std::isfinite(lon) &&
         lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180;
}

// MOTIS v2+ uses Google encoded polylines at precision 6.
// Bound the input and every delta; reject malformed or incomplete geometry rather than drawing a guess.
QVariantList TransitDecodePolyline(QString const & encoded, double precision = 1000000.0)
{
  if (encoded.size() > 500000)
    return {};
  QVariantList result;
  qint64 lat = 0, lon = 0;
  int i = 0;
  auto delta = [&encoded, &i](qint64 & value)
  {
    quint64 n = 0;
    for (int shift = 0; shift <= 30 && i < encoded.size(); shift += 5)
    {
      int const c = encoded.at(i++).unicode() - 63;
      if (c < 0 || c > 63)
        return false;
      n |= static_cast<quint64>(c & 31) << shift;
      if ((c & 32) == 0)
      {
        value = (n & 1) ? -static_cast<qint64>((n >> 1) + 1) : static_cast<qint64>(n >> 1);
        return true;
      }
    }
    return false;
  };
  while (i < encoded.size())
  {
    qint64 dlat = 0, dlon = 0;
    if (!delta(dlat) || !delta(dlon))
      return {};
    lat += dlat;
    lon += dlon;
    double const y = lat / precision, x = lon / precision;
    if (!TransitCoordinate(y, x) || result.size() >= 30000)
      return {};
    result.append(QVariantMap{{"lat", y}, {"lon", x}});
  }
  if (result.size() < 2)
    return {};
  if (result.size() <= 1000)
    return result;
  QVariantList sampled;
  int const stride = (result.size() + 998) / 999;
  for (int i = 0; i < result.size() - 1; i += stride)
    sampled.append(result.at(i));
  sampled.append(result.last());
  return sampled;
}

QString TransitModeName(QString const & mode)
{
  if (mode == "WALK" || mode == "FOOT") return QStringLiteral("Walk");
  if (mode == "SUBWAY") return QStringLiteral("Metro");
  if (mode == "SUBURBAN" || mode == "METRO" || mode == "RAIL" || mode == "REGIONAL_RAIL" ||
      mode == "LONG_DISTANCE") return QStringLiteral("Train");
  if (mode == "BUS" || mode == "COACH") return QStringLiteral("Bus");
  if (mode == "TRAM" || mode == "LIGHT_RAIL") return QStringLiteral("Tram");
  if (mode == "FERRY") return QStringLiteral("Ferry");
  return mode.isEmpty() ? QStringLiteral("Transport") : mode.toLower().replace('_', ' ');
}

QVariantMap TransitStop(QJsonObject const & obj)
{
  QString track = TransitText(obj, "track");
  if (track.isEmpty())
    track = TransitText(obj, "scheduledTrack");
  if (track.isEmpty()) track = TransitText(obj, "platformCode");
  auto const arrival = TransitTime(obj.value("arrival")), departure = TransitTime(obj.value("departure"));
  auto const scheduled = TransitTime(obj.value("scheduledDeparture"));
  auto const scheduledArrival = TransitTime(obj.value("scheduledArrival"));
  QVariantMap result{{"scheduledDepartureEpoch", scheduled.isValid() ? scheduled.toMSecsSinceEpoch() : qint64(0)},
                     {"scheduledArrivalEpoch", scheduledArrival.isValid() ? scheduledArrival.toMSecsSinceEpoch() : qint64(0)},
                     {"name", TransitText(obj, "name")}, {"stopId", TransitText(obj, "stopId")},
                     {"platform", track}, {"arrival", TransitTimeLabel(arrival)},
                     {"departure", TransitTimeLabel(departure)},
                     {"arrivalEpoch", arrival.isValid() ? arrival.toMSecsSinceEpoch() : qint64(0)},
                     {"departureEpoch", departure.isValid() ? departure.toMSecsSinceEpoch() : qint64(0)}};
  double const lat = obj.value("lat").toDouble(1000), lon = obj.value("lon").toDouble(1000);
  if (TransitCoordinate(lat, lon))
  {
    result["lat"] = lat;
    result["lon"] = lon;
  }
  return result;
}

QVariantList TransitParse(QJsonArray const & values, bool arriveBy, bool withAlternatives = true, bool tmb = false)
{
  QVariantList routes;
  for (auto const & val : values)
  {
    auto const obj = val.toObject();
    auto const start = TransitTime(obj.value("startTime"));
    auto const end = TransitTime(obj.value("endTime"));
    qint64 const seconds = start.secsTo(end);
    auto const rawLegs = obj.value("legs").toArray();
    if (!start.isValid() || !end.isValid() || seconds < 0 || seconds > 7 * 86400 ||
        rawLegs.isEmpty() || rawLegs.size() > 80)
      continue;
    QVariantList legs;
    QStringList lines;
    int walking = 0, vehicles = 0, live = 0;
    bool valid = true;
    for (auto const & raw : rawLegs)
    {
      auto const leg = raw.toObject();
      QString const mode = TransitText(leg, "mode");
      auto const from = leg.value("from").toObject(), to = leg.value("to").toObject();
      auto const dep = TransitTime(leg.value("startTime")), arr = TransitTime(leg.value("endTime"));
      if (mode.isEmpty() || !dep.isValid() || !arr.isValid() || dep.secsTo(arr) < 0 ||
          dep.secsTo(arr) > 7 * 86400)
      {
        valid = false;
        break;
      }
      int const duration = static_cast<int>(dep.secsTo(arr));
      bool const walk = mode == "WALK" || mode == "FOOT";
      bool const realTime = !walk && leg.value("realTime").toBool(false);
      QString line = TransitText(leg, "displayName");
      if (line.isEmpty()) line = TransitText(leg, "routeShortName");
      if (line.isEmpty()) line = TransitText(leg, "routeLongName");
      if (line.isEmpty() && tmb) line = TransitText(leg, "route");
      QString const label = TransitModeName(mode);
      if (line.isEmpty()) line = label;
      if (walk)
        walking += duration;
      else
      {
        ++vehicles;
        if (realTime) ++live;
        lines.append(line);
      }

      QString color = TransitText(leg, "routeColor");
      if (!color.startsWith('#')) color.prepend('#');
      static QRegularExpression const validColor(QStringLiteral("^#[0-9A-Fa-f]{6}$"));
      if (!validColor.match(color).hasMatch())
        color = QStringLiteral("#2676c7");

      QVariantList stops;
      for (auto const & stop : leg.value("intermediateStops").toArray())
      {
        if (stops.size() >= 250) break;
        stops.append(TransitStop(stop.toObject()));
      }

      // Keep walking instruction data verbatim in a compact form for the details view.
      // Do not infer a maneuver where the server does not supply one.
      QVariantList steps;
      for (auto const & value : leg.value("steps").toArray())
      {
        if (steps.size() >= 200) break;
        auto const step = value.toObject();
        QString street = TransitText(step, "streetName");
        if (street.isEmpty()) street = TransitText(step, "name");
        QString direction = TransitText(step, "relativeDirection");
        if (direction.isEmpty()) direction = TransitText(step, "type");
        if (direction.isEmpty() && street.isEmpty()) continue;
        double const meters = step.value("distance").toDouble(-1);
        steps.append(QVariantMap{{"street", street},
                                 {"direction", direction.toLower().replace('_', ' ')},
                                 {"distance", meters >= 0 && meters < 1000000 ?
                                      QString::number(qRound(meters)) + " m" : QString()}});
      }

      auto const geom = leg.value("legGeometry").toObject();
      auto const geometry = TransitDecodePolyline(geom.value("points").toString(), tmb ? 100000.0 : 1000000.0);
      QVariantList alternatives;
      // A MOTIS leg alternative is a sequence of ingress, transit and egress legs.
      // Only accept exact-stop, same-service alternatives without a new footpath.
      // The controller separately checks connection feasibility before switching.
      if (withAlternatives && !walk && !tmb)
      {
        for (auto const & alternative : leg.value("alternatives").toArray())
        {
          if (alternatives.size() >= 8) break;
          auto seq = alternative.toArray();
          if (seq.isEmpty()) seq = alternative.toObject().value("legs").toArray();
          if (seq.size() != 3) continue;
          auto const middle = seq.at(1).toObject();
          auto const shortWalk = [](QJsonValue const & raw)
          {
            if (raw.isNull()) return true;
            auto const step = raw.toObject();
            auto const mode = step.value("mode").toString();
            auto const a = TransitTime(step.value("startTime")), b = TransitTime(step.value("endTime"));
            return (mode == "WALK" || mode == "FOOT") && a.isValid() && b.isValid() && a.secsTo(b) == 0;
          };
          if (!shortWalk(seq.at(0)) || !shortWalk(seq.at(2)) || middle.value("mode").toString() != mode) continue;
          auto const mf = middle.value("from").toObject(), mt = middle.value("to").toObject();
          if (from.value("stopId").toString().isEmpty() || to.value("stopId").toString().isEmpty() ||
              mf.value("stopId") != from.value("stopId") || mt.value("stopId") != to.value("stopId") ||
              middle.value("headsign") != leg.value("headsign") || middle.value("cancelled").toBool()) continue;
          QJsonArray singleLeg; singleLeg.append(middle);
          QJsonObject single{{"startTime", middle.value("startTime")}, {"endTime", middle.value("endTime")}, {"legs", singleLeg}};
          QJsonArray one; one.append(single);
          auto const parsed = TransitParse(one, false, false);
          if (parsed.isEmpty()) continue;
          auto const alt = parsed.first().toMap().value("legs").toList().first().toMap();
          if (alt.value("line").toString() != line || alt.value("tripId").toString().isEmpty() ||
              alt.value("tripId") == leg.value("tripId").toString() || alt.value("geometry").toList().size() < 2) continue;
          alternatives.append(alt);
        }
      }
      legs.append(QVariantMap{{"alternatives", alternatives}, {"mode", label}, {"line", line}, {"walk", walk}, {"color", color},
                              {"headsign", TransitText(leg, "headsign")}, {"from", TransitStop(from)},
                              {"to", TransitStop(to)}, {"departure", TransitTimeLabel(dep)},
                              {"arrival", TransitTimeLabel(arr)}, {"minutes", (duration + 59) / 60},
                              {"distanceMeters", leg.value("distance").toDouble(-1)},
                              {"stopCount", leg.value("intermediateStops").isArray() ? stops.size()+1 : 0},
                              {"departureEpoch", dep.toMSecsSinceEpoch()}, {"arrivalEpoch", arr.toMSecsSinceEpoch()},
                              {"tripId", leg.value("tripId").toString()},
                              {"cancelled", leg.value("cancelled").toBool(false)},
                              {"realTime", realTime}, {"stops", stops}, {"steps", steps},
                              {"geometry", geometry}});
    }
    if (!valid || legs.isEmpty() || vehicles == 0)
      continue;
    auto const transferValue = obj.value("transfers");
    int const transfers = transferValue.isDouble() ?
      std::max(0, transferValue.toInt()) : std::max(0, vehicles - 1);
    QString status = live == 0 ? QStringLiteral("Scheduled") :
                     live == vehicles ? QStringLiteral("Live data at last fetch") :
                     QStringLiteral("Mixed live / scheduled");
    routes.append(QVariantMap{{"id", tmb ? QString() : obj.value("id").toString()}, {"provider", tmb ? QStringLiteral("TMB") : QStringLiteral("Transitous")},
                             {"credits", tmb ? QStringLiteral("Transports Metropolitans de Barcelona (TMB)") : QString()},
                             {"updatedEpoch", QDateTime::currentMSecsSinceEpoch()}, {"departure", TransitTimeLabel(start)}, {"arrival", TransitTimeLabel(end)},
                             {"arrivalEpoch", end.toMSecsSinceEpoch()}, {"departureEpoch", start.toMSecsSinceEpoch()},
                             {"minutes", static_cast<int>((seconds + 59) / 60)},
                             {"walkMinutes", (walking + 59) / 60}, {"transfers", transfers},
                             {"lines", lines.join(QStringLiteral("  /  "))},
                             {"status", status}, {"legs", legs}});
    if (routes.size() >= 12)
      break;
  }
  std::stable_sort(routes.begin(), routes.end(), [arriveBy](QVariant const & a, QVariant const & b)
  {
    if (arriveBy)
      return a.toMap().value("departureEpoch").toLongLong() > b.toMap().value("departureEpoch").toLongLong();
    return a.toMap().value("arrivalEpoch").toLongLong() < b.toMap().value("arrivalEpoch").toLongLong();
  });
  return routes;
}

// HERE Flexible Polyline v1: URL-safe base64 varints, with optional third dimension.
QVariantList HereGeometry(QString const & encoded)
{
  if (encoded.size() > 500000) return {};
  static QString const alphabet = QStringLiteral("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_");
  int index = 0;
  auto read = [&](quint64 & v)
  {
    v = 0;
    for (int shift = 0; shift <= 55 && index < encoded.size(); shift += 5)
    {
      int const c = alphabet.indexOf(encoded.at(index++));
      if (c < 0) return false;
      v |= static_cast<quint64>(c & 31) << shift;
      if (!(c & 32)) return true;
    }
    return false;
  };
  quint64 version = 0, header = 0;
  if (!read(version) || version != 1 || !read(header) || header > 2047) return {};
  int const precision = static_cast<int>(header & 15), third = static_cast<int>((header >> 4) & 7);
  if (precision > 10) return {};
  double const factor = std::pow(10.0, precision);
  auto signedValue = [](quint64 v) -> qint64 { return (v & 1) ? -static_cast<qint64>((v >> 1) + 1) : static_cast<qint64>(v >> 1); };
  qint64 lat = 0, lon = 0;
  QVariantList points;
  while (index < encoded.size())
  {
    quint64 a = 0, b = 0, c = 0;
    if (!read(a) || !read(b) || (third && !read(c)) || a > 4000000000000ULL || b > 4000000000000ULL) return {};
    lat += signedValue(a); lon += signedValue(b);
    double const y = lat / factor, x = lon / factor;
    if (!TransitCoordinate(y, x) || points.size() >= 30000) return {};
    points.append(QVariantMap{{"lat", y}, {"lon", x}});
  }
  if (points.size() < 2) return {};
  if (points.size() <= 1000) return points;
  QVariantList sampled;
  int const stride = (points.size() + 998) / 999;
  for (int i = 0; i < points.size() - 1; i += stride) sampled.append(points.at(i));
  sampled.append(points.last());
  return sampled;
}

QVariantMap HereStop(QJsonObject const & event)
{
  auto const place = event.value("place").toObject();
  auto const location = place.value("location").toObject();
  QJsonObject normalized{{"name", place.value("name")}, {"stopId", place.value("id")},
                         {"lat", location.value("lat")}, {"lon", location.value("lng")},
                         {"arrival", event.value("time")}, {"departure", event.value("time")},
                         {"track", place.value("platform")}};
  if (!normalized.value("track").isString()) normalized["track"] = event.value("platform");
  return TransitStop(normalized);
}

QString HereMode(QString const & mode)
{
  if (mode == "subway") return QStringLiteral("Metro");
  if (mode == "lightRail") return QStringLiteral("Tram");
  if (mode == "ferry") return QStringLiteral("Ferry");
  if (mode.contains("Train", Qt::CaseInsensitive)) return QStringLiteral("Train");
  if (mode.contains("bus", Qt::CaseInsensitive)) return QStringLiteral("Bus");
  return mode.isEmpty() ? QStringLiteral("Transport") : mode;
}

QVariantList HereParse(QJsonArray const & values, bool arriveBy)
{
  QVariantList routes;
  for (auto const & raw : values)
  {
    auto const obj = raw.toObject();
    auto const sections = obj.value("sections").toArray();
    if (sections.isEmpty() || sections.size() > 80) continue;
    QVariantList legs;
    QStringList lines, credits;
    int walking = 0, vehicles = 0;
    bool valid = true;
    QDateTime start, end;
    for (auto const & value : sections)
    {
      auto const s = value.toObject();
      QString const type = TransitText(s, "type");
      bool const walk = type == "pedestrian";
      if (!walk && type != "transit") { valid = false; break; }
      auto const from = s.value("departure").toObject(), to = s.value("arrival").toObject();
      auto const dep = TransitTime(from.value("time")), arr = TransitTime(to.value("time"));
      if (!dep.isValid() || !arr.isValid() || dep.secsTo(arr) < 0 || dep.secsTo(arr) > 7 * 86400)
      { valid = false; break; }
      if (!start.isValid()) start = dep;
      end = arr;
      auto const transport = s.value("transport").toObject();
      QString const label = walk ? QStringLiteral("Walk") : HereMode(TransitText(transport, "mode"));
      QString line = TransitText(transport, "name");
      if (line.isEmpty()) line = label;
      int const seconds = static_cast<int>(dep.secsTo(arr));
      if (walk) walking += seconds;
      else { ++vehicles; lines.append(line); }
      QString color = TransitText(transport, "color");
      if (!color.startsWith('#')) color.prepend('#');
      static QRegularExpression const colorRx(QStringLiteral("^#[0-9A-Fa-f]{6}$"));
      if (!colorRx.match(color).hasMatch()) color = "#2676c7";
      QVariantList stops, steps;
      for (auto const & stop : s.value("intermediateStops").toArray())
      {
        if (stops.size() >= 250) break;
        auto const st = stop.toObject();
        auto const departure = st.value("departure").toObject(), arrival = st.value("arrival").toObject();
        auto result = HereStop(departure.isEmpty() ? arrival : departure);
        auto const at = TransitTime(arrival.value("time"));
        if (at.isValid()) { result["arrivalEpoch"] = at.toMSecsSinceEpoch(); result["arrival"] = TransitTimeLabel(at); }
        stops.append(result);
      }
      for (auto const & action : s.value("actions").toArray())
      {
        if (steps.size() >= 200) break;
        auto const a = action.toObject();
        QString const instruction = TransitText(a, "instruction");
        if (!instruction.isEmpty()) steps.append(QVariantMap{{"direction", instruction}, {"street", QString()}, {"distance", QString()}});
      }
      QStringList incidentTexts;
      for (auto const & item : s.value("incidents").toArray())
      {
        auto const incident = item.toObject();
        auto description = TransitText(incident, "description");
        if (description.isEmpty()) description = TransitText(incident, "summary");
        if (!description.isEmpty()) incidentTexts.append(description);
        if (incidentTexts.size() >= 10) break;
      }
      auto const agency = s.value("agency").toObject();
      auto const agencyName = TransitText(agency, "name");
      if (!agencyName.isEmpty()) credits.append(agencyName);
      for (auto const & attribution : s.value("attributions").toArray())
      {
        auto const a = attribution.toObject();
        QString text = TransitText(a, "text");
        if (text.isEmpty()) text = TransitText(a, "name");
        if (!text.isEmpty()) credits.append(text);
      }
      legs.append(QVariantMap{{"mode", label}, {"line", line}, {"walk", walk}, {"color", color},
                              {"headsign", TransitText(transport, "headsign")}, {"from", HereStop(from)}, {"to", HereStop(to)},
                              {"departure", TransitTimeLabel(dep)}, {"arrival", TransitTimeLabel(arr)},
                              {"departureEpoch", dep.toMSecsSinceEpoch()}, {"arrivalEpoch", arr.toMSecsSinceEpoch()},
                              {"minutes", (seconds + 59) / 60}, {"distanceMeters", s.value("travelSummary").toObject().value("length").toDouble(-1)}, {"tripId", QString()}, {"cancelled", false},
                              {"realTime", false}, {"stops", stops}, {"steps", steps},
                              {"incidents", incidentTexts.join(QStringLiteral(" / "))},
                              {"geometry", HereGeometry(s.value("polyline").toString())}});
    }
    auto const seconds = start.secsTo(end);
    if (!valid || legs.isEmpty() || vehicles == 0 || !start.isValid() || !end.isValid() || seconds < 0 || seconds > 7 * 86400) continue;
    credits.removeDuplicates();
    routes.append(QVariantMap{{"id", QString()}, {"provider", QStringLiteral("HERE")}, {"credits", credits.join(QStringLiteral(" / "))},
                             {"updatedEpoch", QDateTime::currentMSecsSinceEpoch()},
                             {"departure", TransitTimeLabel(start)}, {"arrival", TransitTimeLabel(end)},
                             {"departureEpoch", start.toMSecsSinceEpoch()}, {"arrivalEpoch", end.toMSecsSinceEpoch()},
                             {"minutes", static_cast<int>((seconds + 59) / 60)}, {"walkMinutes", (walking + 59) / 60},
                             {"transfers", std::max(0, vehicles - 1)}, {"lines", lines.join(QStringLiteral(" / "))},
                             {"status", QStringLiteral("Provider times; live status not confirmed")}, {"legs", legs}});
    if (routes.size() >= 12) break;
  }
  std::stable_sort(routes.begin(), routes.end(), [arriveBy](QVariant const & a, QVariant const & b)
  {
    return arriveBy ? a.toMap().value("departureEpoch").toLongLong() > b.toMap().value("departureEpoch").toLongLong()
                    : a.toMap().value("arrivalEpoch").toLongLong() < b.toMap().value("arrivalEpoch").toLongLong();
  });
  return routes;
}

QDateTime LondonTime(QJsonValue const & value)
{
  auto dt = TransitTime(value);
  if (dt.isValid() && dt.timeSpec() == Qt::LocalTime)
    dt.setTimeZone(QTimeZone("Europe/London"));
  return dt;
}

QVariantMap LondonStop(QJsonObject const & obj)
{
  auto result = TransitStop(obj);
  if (result.value("name").toString().isEmpty()) result["name"] = TransitText(obj, "commonName");
  result["stopId"] = TransitText(obj, "naptanId");
  if (result.value("stopId").toString().isEmpty()) result["stopId"] = TransitText(obj, "id");
  if (!result.contains("lat"))
  {
    double const lat = obj.value("lat").toDouble(1000), lon = obj.value("lon").toDouble(1000);
    if (TransitCoordinate(lat, lon)) { result["lat"] = lat; result["lon"] = lon; }
  }
  return result;
}

QVariantList LondonGeometry(QJsonValue const & value)
{
  auto const arr = value.isArray() ? value.toArray() : QJsonDocument::fromJson(value.toString().toUtf8()).array();
  if (arr.size() < 2 || arr.size() > 30000) return {};
  QVariantList result;
  for (auto const & point : arr)
  {
    auto const pair = point.toArray();
    if (pair.size() != 2) return {};
    double const lat = pair.at(0).toDouble(1000), lon = pair.at(1).toDouble(1000);
    // Reject swapped axes or geometry outside the UK, rather than plot it as a real route.
    if (!TransitCoordinate(lat, lon) || lat < 49 || lat > 61 || lon < -9 || lon > 3) return {};
    result.append(QVariantMap{{"lat", lat}, {"lon", lon}});
  }
  if (result.size() <= 1000) return result;
  QVariantList sampled;
  int const stride = (result.size()+998)/999;
  for (int i=0;i<result.size()-1;i+=stride) sampled.append(result.at(i));
  sampled.append(result.last()); return sampled;
}

QVariantList LondonParse(QJsonArray const & journeys, bool arriveBy)
{
  QVariantList routes;
  for (auto const & raw : journeys)
  {
    auto const j = raw.toObject();
    auto const rawLegs = j.value("legs").toArray();
    auto const start = LondonTime(j.value("startDateTime")), end = LondonTime(j.value("arrivalDateTime"));
    auto const total = start.secsTo(end);
    if (!start.isValid() || !end.isValid() || total < 0 || total > 86400 || rawLegs.isEmpty() || rawLegs.size()>80) continue;
    QVariantList legs; QStringList lines; int walking=0, vehicles=0; bool valid=true;
    qint64 last=start.toMSecsSinceEpoch();
    for (auto const & v : rawLegs)
    {
      auto const l = v.toObject();
      auto const mode = TransitText(l.value("mode").toObject(), "id");
      auto const dep = LondonTime(l.value("departureTime")), arr = LondonTime(l.value("arrivalTime"));
      auto const seconds = dep.secsTo(arr);
      if (mode.isEmpty() || !dep.isValid() || !arr.isValid() || seconds<0 || seconds>86400 || dep.toMSecsSinceEpoch()<last)
      { valid=false; break; }
      last=arr.toMSecsSinceEpoch();
      bool const walk = mode=="walking";
      if (!walk && !QStringList{"tube","bus","tram","river-bus","river","train","national-rail","overground","elizabeth-line","dlr","cable-car","coach"}.contains(mode)) { valid=false; break; }
      QString label = walk ? QStringLiteral("Walk") : mode=="tube" ? QStringLiteral("Metro") : mode=="bus" ? QStringLiteral("Bus") : mode=="tram" ? QStringLiteral("Tram") : mode=="river-bus" ? QStringLiteral("Ferry") : QStringLiteral("Train");
      auto const options=l.value("routeOptions").toArray();
      auto const option=options.isEmpty()?QJsonObject():options.at(0).toObject();
      QString line=TransitText(option,"name"); if(line.isEmpty()) line=label;
      auto const instruction=l.value("instruction").toObject(), path=l.value("path").toObject();
      auto const from=LondonStop(l.value("departurePoint").toObject()), to=LondonStop(l.value("arrivalPoint").toObject());
      if (!from.contains("lat") || !to.contains("lat")) { valid=false; break; }
      QVariantList stops;
      for (auto const & s : path.value("stopPoints").toArray())
      {
        auto stop=LondonStop(s.toObject());
        auto const id=stop.value("stopId").toString();
        if (!id.isEmpty() && (id==from.value("stopId").toString() || id==to.value("stopId").toString())) continue;
        if (stop.value("name").toString()==from.value("name").toString() || stop.value("name").toString()==to.value("name").toString()) continue;
        if (stops.size()<250) stops.append(stop);
      }
      if (walk) walking+=static_cast<int>(seconds); else {++vehicles; lines.append(line);}
      legs.append(QVariantMap{{"walk",walk},{"mode",label},{"line",line},{"headsign",TransitText(option,"direction")},
        {"from",from},{"to",to},{"color",QStringLiteral("#2676c7")},{"departure",TransitTimeLabel(dep)},{"arrival",TransitTimeLabel(arr)},
        {"departureEpoch",dep.toMSecsSinceEpoch()},{"arrivalEpoch",arr.toMSecsSinceEpoch()},{"minutes",static_cast<int>((seconds+59)/60)},
        {"distanceMeters",l.value("distance").toDouble(-1)},{"stops",stops},{"geometry",LondonGeometry(path.value("lineString"))},
        {"steps",QVariantList()},{"alternatives",QVariantList()},{"realTime",false},{"cancelled",false},
        {"tripId",QString()},{"instruction",TransitText(instruction,"summary")}});
    }
    if(!valid || vehicles==0 || legs.isEmpty()) continue;
    routes.append(QVariantMap{{"provider",QStringLiteral("TfL")},{"id",QString()},
      {"credits",QStringLiteral("Powered by the Transport for London Journey Planner API")},
      {"departure",TransitTimeLabel(start)},{"arrival",TransitTimeLabel(end)},{"departureEpoch",start.toMSecsSinceEpoch()},
      {"arrivalEpoch",end.toMSecsSinceEpoch()},{"minutes",static_cast<int>((total+59)/60)},
      {"walkMinutes",(walking+59)/60},{"transfers",vehicles-1},{"lines",lines.join(QStringLiteral(" / "))},
      {"status",QStringLiteral("Provider times; live status unconfirmed")},{"updatedEpoch",QDateTime::currentMSecsSinceEpoch()},{"legs",legs}});
    if(routes.size()>=12) break;
  }
  std::stable_sort(routes.begin(),routes.end(),[arriveBy](QVariant const & a,QVariant const & b){
    return arriveBy?a.toMap().value("departureEpoch").toLongLong()>b.toMap().value("departureEpoch").toLongLong():a.toMap().value("arrivalEpoch").toLongLong()<b.toMap().value("arrivalEpoch").toLongLong();});
  return routes;
}

constexpr char kTransitousContact[] = "newuser124531@proton.me";



QString TransitEndpoint(QVariant const & item)
{
  auto const point = item.toMap();
  bool latOk = false, lonOk = false;
  double const lat = point.value("lat").toDouble(&latOk), lon = point.value("lon").toDouble(&lonOk);
  if (!latOk || !lonOk || !TransitCoordinate(lat, lon))
    return {};
  return QString::number(lat, 'f', 6) + ',' + QString::number(lon, 'f', 6);
}
}  // namespace

TransitPlanner::TransitPlanner(QObject * parent) : QObject(parent)
{
  QSettings settings(TransitSettingsFile(), QSettings::IniFormat);
  if (settings.contains("contact")) settings.remove("contact");
  // 0.2.1 persisted every journey change, so do not promote those values into deliberate defaults.
  settings.remove("preferences");
  m_defaultPreferences = settings.value("defaultPreferences", QVariantMap{{"modes", QVariantList{}}, {"rank", 0}, {"accessible", false}}).toMap();
  m_preferences = m_defaultPreferences;
  auto const preferred = settings.value("preferredProvider", QStringLiteral("Transitous")).toString();
  if (QStringList{"Transitous", "HERE"}.contains(preferred)) m_preferredProvider = preferred;
  // A saved key is usable unless the user explicitly disabled HERE.
  m_hereAllowed = settings.value("hereAllowed", true).toBool();
  m_hardwareKeys = false; // Retired experimental media-key interception.
}

TransitPlanner::~TransitPlanner()
{
  if (m_packReply) { QObject::disconnect(m_packReply.data(), nullptr, this, nullptr); m_packReply->abort(); }
  if (m_reply)
  {
    QObject::disconnect(m_reply.data(), nullptr, this, nullptr);
    m_reply->abort();
    m_reply.clear();
  }
}

bool TransitPlanner::liveJourneyUpdates() const
{
  return QSettings(TransitSettingsFile(), QSettings::IniFormat).value("liveJourneyUpdates", true).toBool();
}

void TransitPlanner::setLiveJourneyUpdates(bool enabled)
{
  QSettings(TransitSettingsFile(), QSettings::IniFormat).setValue("liveJourneyUpdates", enabled);
  emit changed();
}

void TransitPlanner::setPreferredProvider(QString const & provider)
{
  if (busy() || !QStringList{"Transitous", "HERE"}.contains(provider)) return;
  m_preferredProvider = provider;
  QSettings(TransitSettingsFile(), QSettings::IniFormat).setValue("preferredProvider", provider);
  emit changed();
}

QString TransitPlanner::sessionCredential(QString const & name) const
{
  return name == "here" ? QString() : m_sessionKeys.value(name).toString();
}

bool TransitPlanner::setSessionCredential(QString const & name, QString const & value)
{
  if (busy() || !QStringList{"tfl", "tmbId", "tmbKey"}.contains(name)) return false;
  auto const key=value.trimmed();
  static QRegularExpression const rx(QStringLiteral("^[A-Za-z0-9_.~-]{1,256}$"));
  if (!key.isEmpty() && !rx.match(key).hasMatch()) return false;
  m_sessionKeys[name]=key;
  emit changed(); return true;
}

void TransitPlanner::clearSessionCredentials()
{
  if (busy()) return;
  m_sessionKeys.clear(); emit changed();
}

QStringList TransitPlanner::cityModules() const
{
  auto const stored = QSettings(TransitSettingsFile(), QSettings::IniFormat).value("cityModules").toStringList();
  QStringList result;
  for (auto const & city : QStringList{"london", "barcelona"})
    if (stored.contains(city)) result.append(city);
  return result;
}

bool TransitPlanner::setCityModule(QString const & city, bool enabled)
{
  if (city != "london" && city != "barcelona") return false;
  auto list = cityModules();
  if (enabled && !list.contains(city)) list.append(city);
  if (!enabled) list.removeAll(city);
  QSettings settings(TransitSettingsFile(), QSettings::IniFormat);
  settings.setValue("cityModules", list);
  settings.sync();
  emit changed();
  return settings.status() == QSettings::NoError;
}

void TransitPlanner::setHardwareKeys(bool enabled)
{
  m_hardwareKeys=enabled;
  QSettings(TransitSettingsFile(), QSettings::IniFormat).setValue("hardwareKeys", enabled);
  emit changed();
}

void TransitPlanner::setPreferences(QVariantMap const & prefs)
{
  if (busy()) return;
  QVariantMap cleaned;
  QStringList modes;
  QStringList const allowed{"SUBWAY", "SUBURBAN", "REGIONAL_RAIL", "LONG_DISTANCE", "HIGHSPEED_RAIL", "NIGHT_RAIL", "BUS", "COACH", "TRAM", "FERRY", "FUNICULAR", "AERIAL_LIFT", "OTHER"};
  for (auto const & mode : prefs.value("modes").toList())
    if (allowed.contains(mode.toString()) && !modes.contains(mode.toString())) modes.append(mode.toString());
  QVariantList list; for (auto const & mode : modes) list.append(mode);
  cleaned["modes"] = list;
  cleaned["rank"] = std::clamp(prefs.value("rank").toInt(), 0, 2);
  cleaned["accessible"] = prefs.value("accessible").toBool();
  m_preferences = cleaned;
  emit changed();
}

void TransitPlanner::setDefaultPreferences(QVariantMap const & prefs)
{
  if (busy()) return;
  setPreferences(prefs);
  m_defaultPreferences = m_preferences;
  QSettings(TransitSettingsFile(), QSettings::IniFormat).setValue("defaultPreferences", m_defaultPreferences);
  emit changed();
}

void TransitPlanner::resetPreferences()
{
  if (busy() || m_preferences == m_defaultPreferences) return;
  m_preferences = m_defaultPreferences;
  emit changed();
}

void TransitPlanner::ApplyPreferences(QUrlQuery & query) const
{
  QStringList modes;
  for (auto const & mode : m_preferences.value("modes").toList()) modes.append(mode.toString());
  if (!modes.isEmpty()) query.addQueryItem("transitModes", modes.join(','));
  if (m_preferences.value("direct").toBool()) query.addQueryItem("maxTransfers", "0");
  int const limit = m_preferences.value("walkLimit").toInt();
  if (limit > 0)
  {
    query.addQueryItem("maxPreTransitTime", QString::number(limit * 60));
    query.addQueryItem("maxPostTransitTime", QString::number(limit * 60));
  }
  int const extra = m_preferences.value("extraTransfer").toInt();
  if (extra > 0) query.addQueryItem("additionalTransferTime", QString::number(extra));
  if (m_preferences.value("accessible").toBool())
  {
    query.addQueryItem("pedestrianProfile", "WHEELCHAIR");
    query.addQueryItem("useRoutedTransfers", "true");
  }
  if (m_preferences.value("scheduledOnly").toBool()) query.addQueryItem("realtimeMode", "OFF");
}

void TransitPlanner::RankItineraries()
{
  int const rank = m_preferences.value("rank").toInt();
  std::stable_sort(m_itineraries.begin(), m_itineraries.end(), [rank](QVariant const & a, QVariant const & b)
  {
    auto const first = a.toMap(), second = b.toMap();
    auto number = [](QVariantMap const & value, char const * field) { return value.value(field).toLongLong(); };
    if (rank)
    {
      char const * field = rank == 1 ? "walkMinutes" : "transfers";
      if (number(first, field) != number(second, field)) return number(first, field) < number(second, field);
    }
    // Prefer precise elapsed time, not provider order or rounded display minutes.
    auto duration = [&](QVariantMap const & value) {
      auto const departure = number(value, "departureEpoch"), arrival = number(value, "arrivalEpoch");
      return departure > 0 && arrival > departure ? arrival - departure : number(value, "minutes") * 60000;
    };
    auto const x = duration(first), y = duration(second);
    if (x != y) return x < y;
    return number(first, "arrivalEpoch") < number(second, "arrivalEpoch");
  });
}

namespace
{
QString SavedTransitFile() { return QFileInfo(TransitSettingsFile()).absolutePath() + QStringLiteral("/saved-journey.json"); }
QVariantMap OfflineSnapshot(QVariantMap const & journey, QVariantList const & endpoints)
{
  bool const networkOnly = journey.value("provider").toString() == "Offline network" && journey.value("networkOnly").toBool();
  if ((!networkOnly && journey.value("provider").toString() != "Transitous" && journey.value("provider").toString() != "Offline timetable") || endpoints.size() != 2 ||
      TransitEndpoint(endpoints.first()).isEmpty() || TransitEndpoint(endpoints.last()).isEmpty()) return {};
  auto legs = journey.value("legs").toList();
  if (legs.isEmpty() || legs.size() > 80) return {};
  // Strip live status and itinerary refresh IDs from stored snapshots. Never store API keys/contact.
  for (auto & value : legs)
  {
    auto leg = value.toMap();
    if (!leg.contains("walk") || (!networkOnly && leg.value("departureEpoch").toLongLong() <= 0) ||
        leg.value("arrivalEpoch").toLongLong() < leg.value("departureEpoch").toLongLong() ||
        leg.value("from").toMap().isEmpty() || leg.value("to").toMap().isEmpty()) return {};
    auto const geometry = leg.value("geometry").toList();
    if (geometry.size() > 1000) return {};
    for (auto const & point : geometry) if (TransitEndpoint(point).isEmpty()) return {};
    leg.remove("alternatives");
    leg["realTime"] = false;
    value = leg;
  }
  auto copy = journey;
  copy["legs"] = legs;
  copy["status"] = networkOnly ? QStringLiteral("Offline network - no timetable; estimated duration excludes waiting") : QStringLiteral("Saved snapshot - no live updates");
  copy["offline"] = true;
  copy.remove("id");
  return QVariantMap{{"schema", 1}, {"savedAt", QDateTime::currentMSecsSinceEpoch()}, {"journey", copy}, {"endpoints", endpoints}};
}
}

namespace
{
QString NetworkPackDir()
{
  return QDir(offline_storage::ActivePath(offline_storage::Kind::Transit)).filePath("Networks");
}
QString LocalPackDir()
{
  return QDir(offline_storage::ActivePath(offline_storage::Kind::Transit)).filePath("Transport");
}
bool LocalPackName(QString const & name)
{
  static QRegularExpression const pattern(QStringLiteral("^[A-Za-z0-9_-]{1,80}\\.json$"));
  return pattern.match(name).hasMatch();
}
}

void TransitPlanner::cancelPack()
{
  ++m_packGeneration;
  if (m_packReply) {
    auto reply = m_packReply.data();
    m_packReply.clear();
    QObject::disconnect(reply, nullptr, this, nullptr);
    reply->abort(); reply->deleteLater();
  }
  m_packBody.clear(); m_packConverting = false;
  m_packMessage = QStringLiteral("Download cancelled. Installed packs unchanged.");
  emit packChanged();
}

namespace
{
struct CityFeed { QString name, source, licence, url, file; };
CityFeed FeedFor(QString const & key)
{
  if (key == "TBX" || key == "TBS")
    return {key == "TBX" ? QStringLiteral("Barcelona - Trambaix") : QStringLiteral("Barcelona - Trambesos"),
            "Powered by TRAM Barcelona", "https://opendata.tram.cat/", "https://opendata.tram.cat/GTFS/zip/" + key + ".zip", "tram-" + key + ".json"};
  if (key == "FGC") return {"Barcelona - FGC", "Ferrocarrils de la Generalitat de Catalunya (FGC) Open Data", "https://dadesobertes.fgc.cat/explore/assets/gtfs_zip/", "https://www.fgc.cat/google/google_transit.zip", "city-FGC.json"};
  if (key == "AMB") return {"Barcelona - AMB buses", "Area Metropolitana de Barcelona (AMB) Open Data", "https://www.amb.cat/en/web/area-metropolitana/dades-obertes", "https://www.ambmobilitat.cat/OpenData/google_transit.zip", "city-AMB.json"};
  if (key == "TMB") return {"Barcelona - TMB", "Transports Metropolitans de Barcelona (TMB)", "https://developer.tmb.cat/", "https://api.tmb.cat/v1/static/datasets/gtfs.zip", "city-TMB.json"};
  return {};
}
}

void TransitPlanner::downloadPack(QString const & key)
{
  auto const feed = FeedFor(key);
  if (packBusy() || feed.url.isEmpty()) return;
  QUrl url(feed.url);
  if (key == "TMB") {
    auto const id = sessionCredential("tmbId"), secret = sessionCredential("tmbKey");
    if (id.isEmpty() || secret.isEmpty()) { m_packMessage = QStringLiteral("TMB requires authorised credentials. Use the international provider for online journeys."); emit packChanged(); return; }
    QUrlQuery query; query.addQueryItem("app_id", id); query.addQueryItem("app_key", secret); url.setQuery(query);
  }
  m_packKey = key; ++m_packGeneration;
  auto const generation = m_packGeneration;
  m_packBody.clear(); m_packMessage = QStringLiteral("Downloading timetable...");
  QNetworkRequest request(url);
  request.setRawHeader("User-Agent", "AtlasFish/1.0.10");
  request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
  request.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
  request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
  request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
  request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
#else
  request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
#endif
  auto reply = m_network.get(request); m_packReply = reply;
  connect(reply, &QNetworkReply::readyRead, this, [this,reply]() {
    m_packBody += reply->readAll();
    if (m_packBody.size() > 16*1024*1024) { cancelPack(); m_packMessage = QStringLiteral("Feed exceeds the download limit."); emit packChanged(); }
  });
  QTimer::singleShot(60000, this, [this,generation]() { if (m_packGeneration==generation && m_packReply) { cancelPack(); m_packMessage=QStringLiteral("Timetable download timed out."); emit packChanged(); } });
  connect(reply, &QNetworkReply::finished, this, [this,reply,generation,key,feed]() {
    if (m_packReply.data()!=reply || m_packGeneration!=generation) return;
    m_packReply.clear();
    m_packBody += reply->readAll();
    bool ok = reply->error()==QNetworkReply::NoError && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()==200;
    reply->deleteLater();
    if (!ok || m_packBody.size()>16*1024*1024) { m_packBody.clear(); m_packMessage=QStringLiteral("Could not download the timetable. Existing packs were kept."); emit packChanged(); return; }
    QVariantMap tables;
    try { for (auto const & entry:gtfs::Tables(m_packBody.toStdString())) tables.insert(QString::fromStdString(entry.first),QString::fromUtf8(entry.second.data(),static_cast<int>(entry.second.size()))); }
    catch (std::exception const &) { m_packBody.clear(); m_packMessage=QStringLiteral("The downloaded archive is invalid or too large."); emit packChanged(); return; }
    m_packBody.clear();
    QTimeZone zone("Europe/Madrid");
    if (!zone.isValid()) { m_packMessage=QStringLiteral("Madrid time zone unavailable."); emit packChanged(); return; }
    QDate const today=QDateTime::currentDateTimeUtc().toTimeZone(zone).date();
    QVariantList days;
    for (int i=-3;i<=14;++i) { auto date=today.addDays(i); days.append(QVariantMap{{"date",date.toString("yyyyMMdd")},{"weekday",date.dayOfWeek()-1},{"base",QDateTime(date,QTime(12,0),zone).toMSecsSinceEpoch()-43200000LL},{"midnight",QDateTime(date,QTime(0,0),zone).toMSecsSinceEpoch()},{"offset",i}}); }
    QVariantMap meta{{"name",feed.name},{"source",feed.source},{"licence",feed.licence},{"timezone",QStringLiteral("Europe/Madrid")},{"created",QDateTime::currentMSecsSinceEpoch()},{"days",days},{"feedKey",key}};
    m_packConverting=true; m_packMessage=QStringLiteral("Preparing offline timetable..."); emit packChanged();
    emit packTablesReady(QString::number(generation),tables,meta);
  });
  emit packChanged();
}

void TransitPlanner::finishPack(QString const & generation, QVariantMap const & pack, QString const & error)
{
  if (!m_packConverting || generation != QString::number(m_packGeneration)) return;
  m_packConverting=false;
  auto const now=QDateTime::currentMSecsSinceEpoch();
  auto const bytes=QJsonDocument::fromVariant(pack).toJson(QJsonDocument::Compact);
  auto const feed = FeedFor(m_packKey);
  bool ok=!feed.file.isEmpty() && error.isEmpty() && pack.value("schema").toInt()==1 && pack.value("validFrom").toLongLong()<=now && pack.value("validUntil").toLongLong()>now && pack.value("source").toString()==feed.source && pack.value("licence").toString()==feed.licence && pack.value("name").toString()==feed.name && !pack.value("trips").toList().isEmpty() && pack.value("trips").toList().size()<=30000 && !pack.value("stops").toList().isEmpty() && bytes.size()<=12*1024*1024;
  if (ok) {
    auto const directory = LocalPackDir();
    QSaveFile file(QDir(directory).filePath(feed.file));
    file.setDirectWriteFallback(false);
    ok=offline_storage::EnsureDirectory(directory) && file.open(QIODevice::WriteOnly) &&
       file.write(bytes)==bytes.size() && file.commit();
  }
  m_packMessage=ok?QStringLiteral("Timetable installed. Ready for offline planning."):(error.isEmpty()?QStringLiteral("Could not install a valid timetable. Existing packs were kept."):error.left(240));
  emit packChanged(); if(ok) emit changed();
}

QVariantMap TransitPlanner::personalPlace(QString const & key) const
{
  if (key != "home" && key != "work") return {};
  auto const value = QSettings(TransitSettingsFile(), QSettings::IniFormat).value("personal/" + key).toMap();
  return TransitEndpoint(value).isEmpty() ? QVariantMap() : value;
}

bool TransitPlanner::setPersonalPlace(QString const & key, QVariantMap const & place)
{
  if ((key != "home" && key != "work") || TransitEndpoint(place).isEmpty()) return false;
  QVariantMap const value{{"lat", place.value("lat")}, {"lon", place.value("lon")},
                          {"name", place.value("name").toString().left(300)}};
  QSettings settings(TransitSettingsFile(), QSettings::IniFormat);
  settings.setValue("personal/" + key, value);
  settings.sync();
  emit changed();
  return settings.status() == QSettings::NoError;
}

void TransitPlanner::clearPersonalPlace(QString const & key)
{
  if (key != "home" && key != "work") return;
  QSettings settings(TransitSettingsFile(), QSettings::IniFormat);
  settings.remove("personal/" + key);
  settings.sync();
  emit changed();
}

QString TransitPlanner::localPackDirectory() const
{
  return LocalPackDir();
}

QStringList TransitPlanner::localPacks() const
{
  QDir dir(LocalPackDir());
  QStringList result;
  for (auto const & name : dir.entryList(QStringList{QStringLiteral("*.json")}, QDir::Files | QDir::NoSymLinks, QDir::Name))
    if (LocalPackName(name) && result.size() < 50) result.append(name);
  return result;
}

QVariantMap TransitPlanner::readLocalPack(QString const & name) const
{
  if (!LocalPackName(name)) return {};
  QString const path = QDir(LocalPackDir()).filePath(name);
  QFileInfo const info(path);
  if (!info.isFile() || info.isSymLink() || info.size() <= 0 || info.size() > 12 * 1024 * 1024) return {};
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return {};
  auto const data = file.read(12 * 1024 * 1024 + 1);
  if (data.size() > 12 * 1024 * 1024) return {};
  QJsonParseError error;
  auto const doc = QJsonDocument::fromJson(data, &error);
  if (error.error != QJsonParseError::NoError || !doc.isObject() || doc.object().value("schema").toInt() != 1) return {};
  auto pack = doc.toVariant().toMap();
  pack["fileName"] = name;
  return pack;
}

bool TransitPlanner::networkOffline() const
{
  // A missing bearer backend is not proof of disconnection. Prefer an online
  // attempt if the OS cannot describe its connectivity.
  if (m_network.networkAccessible() == QNetworkAccessManager::NotAccessible) return true;
  if (!m_bearer.allConfigurations().isEmpty()) return !m_bearer.isOnline();
  // If the bearer plugin is absent, a complete lack of a running non-loopback
  // interface with an address is also evidence of local disconnection.
  for (auto const & iface : QNetworkInterface::allInterfaces())
  {
    auto const flags = iface.flags();
    if (flags.testFlag(QNetworkInterface::IsUp) && flags.testFlag(QNetworkInterface::IsRunning) &&
        !flags.testFlag(QNetworkInterface::IsLoopBack) && !iface.addressEntries().isEmpty()) return false;
  }
  return true;
}

void TransitPlanner::BeginNetworkFallback()
{
  m_networkFallback = true;
  m_itineraries.clear(); m_refreshed.clear(); m_error.clear();
  m_provider = QStringLiteral("Offline network");
  emit changed();
}

bool TransitPlanner::requestOfflineNetwork()
{
  if (busy() || !networkOffline()) return false;
  BeginNetworkFallback();
  return true;
}

namespace
{
QString BundledNetworkPath(QString const & city)
{
  return QStringLiteral(ATLASFISH_DATA_DIR "/qml/pages/city_catalogue/") + city + QStringLiteral(".qz");
}
constexpr qint64 kCityRawLimit = 24 * 1024 * 1024;
bool CityFileReady(QFileInfo const & info, qint64 limit)
{
  return info.isFile() && !info.isSymLink() && info.size() > 0 && info.size() <= limit;
}
QByteArray ReadCityFile(QString const & path, bool compressed, QByteArray const & expectedSha = {})
{
  qint64 const limit = kCityRawLimit + (compressed ? 65536 : 0);
  if (!CityFileReady(QFileInfo(path), limit)) return {};
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return {};
  auto const bytes = file.read(limit + 1);
  if (bytes.isEmpty() || bytes.size() > limit) return {};
  if (!expectedSha.isEmpty() && QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex() != expectedSha) return {};
  if (!compressed) return bytes;
  // Qt's qCompress format: big-endian raw length followed by zlib data.
  if (bytes.size() < 6) return {};
  auto const * p = reinterpret_cast<unsigned char const *>(bytes.constData());
  quint32 const size = (quint32(p[0]) << 24) | (quint32(p[1]) << 16) | (quint32(p[2]) << 8) | quint32(p[3]);
  if (size == 0 || size > kCityRawLimit) return {};
  // Use a bounded destination rather than qUncompress's dynamic growth on malformed input.
  QByteArray raw(static_cast<int>(size), '\0');
  uLongf actual = static_cast<uLongf>(size);
  if (::uncompress(reinterpret_cast<Bytef *>(raw.data()), &actual,
                   reinterpret_cast<Bytef const *>(bytes.constData()+4),
                   static_cast<uLong>(bytes.size()-4)) != Z_OK || actual != size) return {};
  return raw;
}
}

QVariantMap TransitPlanner::networkPackInfo(QString const & city) const
{
  if (city != "london" && city != "barcelona") return {};
  QFileInfo const local(QDir(NetworkPackDir()).filePath(city + ".json"));
  QFileInfo const bundle(BundledNetworkPath(city));
  bool const imported = CityFileReady(local, kCityRawLimit);
  bool const bundled = CityFileReady(bundle, kCityRawLimit + 65536);
  bool const enabled = cityModules().contains(city);
  auto const info = imported ? local : bundle;
  return QVariantMap{{"present", imported || bundled}, {"enabled", enabled},
    {"bundled", bundled}, {"imported", imported},
    {"bytes", (imported || bundled) ? info.size() : qint64(0)},
    {"modified", (imported || bundled) ? info.lastModified().toMSecsSinceEpoch() : qint64(0)}};
}

QString TransitPlanner::networkData(QVariantList const & endpoints) const
{
  if (!m_networkFallback || endpoints.size() != 2 || TransitEndpoint(endpoints.first()).isEmpty() || TransitEndpoint(endpoints.last()).isEmpty()) return {};
  auto contains = [&](QJsonArray const & bounds) {
    if (bounds.size() != 4) return false;
    for (auto const & v : bounds) if (!v.isDouble() || !std::isfinite(v.toDouble())) return false;
    double const s=bounds[0].toDouble(), w=bounds[1].toDouble(), n=bounds[2].toDouble(), e=bounds[3].toDouble();
    if (s>=n || w>=e || s< -85 || n>85 || w< -180 || e>180) return false;
    for (auto const & endpoint : endpoints) {
      auto const p=endpoint.toMap(); double const lat=p.value("lat").toDouble(), lon=p.value("lon").toDouble();
      if (lat<s || lat>n || lon<w || lon>e) return false;
    }
    return true;
  };
  // Independent, content-addressed region files. Select smallest covering region,
  // without loading every installed graph or accessing the network.
  struct Candidate { QString path; QByteArray sha; double area; };
  std::vector<Candidate> candidates;
  QDir const root(NetworkPackDir());
  static QRegularExpression const idRx(QStringLiteral("^[a-z0-9][a-z0-9-]{0,63}$"));
  static QRegularExpression const shaRx(QStringLiteral("^[a-f0-9]{64}$"));
  auto const regions=root.entryInfoList(QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks,QDir::Name);
  for (auto const & region : regions.mid(0,512)) {
    if (!idRx.match(region.fileName()).hasMatch()) continue;
    auto const path=QDir(region.absoluteFilePath()).filePath("manifest.json");
    if (!CityFileReady(QFileInfo(path),16384)) continue;
    QFile f(path); if (!f.open(QIODevice::ReadOnly)) continue;
    auto const m=QJsonDocument::fromJson(f.read(16385)).object();
    auto const sha=m.value("sha256").toString(); auto const bounds=m.value("bounds").toArray();
    if (m.value("schema").toInt()!=1 || m.value("region").toString()!=region.fileName() || !shaRx.match(sha).hasMatch() || !contains(bounds)) continue;
    auto const data=QDir(region.absoluteFilePath()).filePath(QStringLiteral("network-")+sha+QStringLiteral(".qz"));
    if (!CityFileReady(QFileInfo(data),kCityRawLimit+65536)) continue;
    candidates.push_back({data,sha.toLatin1(),(bounds[2].toDouble()-bounds[0].toDouble())*(bounds[3].toDouble()-bounds[1].toDouble())});
  }
  std::stable_sort(candidates.begin(),candidates.end(),[](Candidate const & a,Candidate const & b){return a.area<b.area;});
  for (auto const & c : candidates) {
    auto const raw=ReadCityFile(c.path,true,c.sha);
    if (!raw.isEmpty()) return QString::fromUtf8(raw);
  }
  // Migration fallback: previous city data, if already present. No activation,
  // download, or new city-specific dependency is required.
  for (auto const & region : QStringList{"london","barcelona"}) {
    auto const b=region=="london"?QJsonArray{51.25,-0.55,51.75,0.35}:QJsonArray{40.9,1.4,42.0,3.1};
    if (!contains(b)) continue;
    auto bytes=ReadCityFile(root.filePath(region+".json"),false);
    if (bytes.isEmpty()) bytes=ReadCityFile(BundledNetworkPath(region),true);
    if (!bytes.isEmpty()) return QString::fromUtf8(bytes);
  }
  return {};
}

void TransitPlanner::setNetworkResults(QVariantList const & routes, QString const & error)
{
  if (!m_networkFallback) return;
  m_networkFallback = false;
  m_itineraries = routes;
  RankItineraries();
  m_itineraries = m_itineraries.mid(0, 4);
  m_error = error;
  emit changed();
}

void TransitPlanner::setLocalResults(QVariantList const & routes, QString const & error)
{
  if (busy()) return;
  m_provider = QStringLiteral("Offline timetable");
  m_itineraries = routes;
  RankItineraries();
  m_itineraries = m_itineraries.mid(0, 4);
  m_refreshed.clear();
  m_error = error;
  emit changed();
}

bool TransitPlanner::hasSavedJourney() const { return QFileInfo::exists(SavedTransitFile()); }

bool TransitPlanner::saveJourney(QVariantMap const & journey, QVariantList const & endpoints)
{
  return saveJourneyAt(journey, endpoints, 0);
}

bool TransitPlanner::saveJourneyAt(QVariantMap const & journey, QVariantList const & endpoints, int leg)
{
  auto snapshot = OfflineSnapshot(journey, endpoints);
  if (snapshot.isEmpty() || leg < 0 || leg >= journey.value("legs").toList().size()) return false;
  snapshot["resumeLeg"] = leg;
  auto const bytes = QJsonDocument::fromVariant(snapshot).toJson(QJsonDocument::Compact);
  if (bytes.size() > kMaxBody) return false;
  QSaveFile file(SavedTransitFile());
  if (!file.open(QIODevice::WriteOnly)) return false;
  if (!file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) || file.write(bytes) != bytes.size())
  { file.cancelWriting(); return false; }
  if (!file.commit()) return false;
  emit changed();
  return true;
}

QVariantMap TransitPlanner::loadJourney() const
{
  QFile file(SavedTransitFile());
  if (!file.open(QIODevice::ReadOnly) || file.size() > kMaxBody) return {};
  auto const obj = QJsonDocument::fromJson(file.readAll()).toVariant().toMap();
  if (obj.value("schema").toInt() != 1) return {};
  auto validated = OfflineSnapshot(obj.value("journey").toMap(), obj.value("endpoints").toList());
  if (validated.isEmpty()) return {};
  validated["savedAt"] = obj.value("savedAt");
  auto journey = validated.value("journey").toMap();
  journey["resumeLeg"] = std::clamp(obj.value("resumeLeg").toInt(), 0, journey.value("legs").toList().size() - 1);
  validated["journey"] = journey;
  return validated;
}

bool TransitPlanner::deleteJourney()
{
  bool const success = !hasSavedJourney() || QFile::remove(SavedTransitFile());
  emit changed();
  return success;
}

QVariantList TransitPlanner::favouriteStops() const
{
  return QSettings(TransitSettingsFile(), QSettings::IniFormat).value("favouriteStops").toList();
}

bool TransitPlanner::saveFavouriteStop(QVariantMap const & stop)
{
  auto list = favouriteStops();
  auto const name = stop.value("name").toString().left(300), id = stop.value("stopId").toString().left(400), coord = TransitEndpoint(stop);
  if (id.isEmpty() && coord.isEmpty()) return false;
  for (auto const & item : list)
  {
    auto const old = item.toMap();
    if ((!id.isEmpty() && old.value("stopId").toString() == id) || (!coord.isEmpty() && TransitEndpoint(old) == coord)) return true;
  }
  if (list.size() >= 50) return false;
  QVariantMap value{{"name", name}, {"stopId", id}};
  if (!coord.isEmpty()) { value["lat"] = stop.value("lat"); value["lon"] = stop.value("lon"); }
  list.append(value);
  QSettings settings(TransitSettingsFile(), QSettings::IniFormat); settings.setValue("favouriteStops", list); settings.sync();
  emit changed(); return settings.status() == QSettings::NoError;
}

void TransitPlanner::removeFavouriteStop(int index)
{
  auto list = favouriteStops();
  if (index < 0 || index >= list.size()) return;
  list.removeAt(index);
  QSettings(TransitSettingsFile(), QSettings::IniFormat).setValue("favouriteStops", list);
  emit changed();
}

void TransitPlanner::departures(QVariantMap const & stop, qint64 time)
{
  if (busy()) return;
  m_error.clear(); m_departureRows.clear(); m_boardUpdated = 0; m_boardName.clear();
  auto const id = stop.value("stopId").toString().trimmed();
  auto const center = TransitEndpoint(stop);
  if ((id.isEmpty() && center.isEmpty()) || id.size() > 400) return Fail(QStringLiteral("Choose a station or a map position."));
  if (!QSslSocket::supportsSsl()) return Fail(QStringLiteral("HTTPS is required for departures."));
  if (m_lastRequest.isValid() && m_lastRequest.elapsed() < 3000) return Fail(QStringLiteral("Allow three seconds between requests."));
  m_boardName = stop.value("name").toString();
  QUrl url(QStringLiteral("https://api.transitous.org/api/v6/stoptimes")); QUrlQuery query;
  if (!id.isEmpty()) query.addQueryItem("stopId", id);
  if (!center.isEmpty()) { query.addQueryItem("center", center); query.addQueryItem("radius", id.isEmpty() ? "250" : "30"); }
  query.addQueryItem("n", "30");
  query.addQueryItem("arriveBy", "false");
  query.addQueryItem("time", QDateTime::fromMSecsSinceEpoch(time > 0 ? time : QDateTime::currentMSecsSinceEpoch(), Qt::UTC).toString(Qt::ISODate));
  url.setQuery(query); Fetch(url, 0, false, false, true);
}

QString TransitPlanner::defaultDateTime() const
{
  return QDateTime::currentDateTime().addSecs(1800).toString(QStringLiteral("yyyy-MM-dd HH:mm"));
}

void TransitPlanner::Fail(QString const & message)
{
  m_error = message;
  emit changed();
}

void TransitPlanner::cancel()
{
  if (m_networkFallback) { m_networkFallback = false; m_error = QStringLiteral("Search cancelled."); emit changed(); return; }
  if (!m_reply)
    return;
  auto * reply = m_reply.data();
  m_reply.clear();
  QObject::disconnect(reply, nullptr, this, nullptr);
  reply->abort();
  reply->deleteLater();
  m_body.clear();
  m_error = QStringLiteral("Search cancelled.");
  emit changed();
}

void TransitPlanner::request(QVariantList const & endpoints, int mode, QString const & dateTime)
{
  if (busy()) return;
  m_itineraries.clear();
  m_refreshed.clear();
  m_error.clear();
  if (endpoints.size() != 2)
    return Fail(QStringLiteral("Choose a start and destination, without intermediate stops."));
  QString const from = TransitEndpoint(endpoints.at(0)), to = TransitEndpoint(endpoints.at(1));
  if (from.isEmpty() || to.isEmpty() || from == to)
    return Fail(QStringLiteral("Choose two different, valid locations."));
  if (requestOfflineNetwork()) return;
  if (!QSslSocket::supportsSsl())
    return Fail(QStringLiteral("HTTPS is unavailable. The request was not sent."));
  if (m_lastTransitousSearch.isValid() && m_lastTransitousSearch.elapsed() < 3000)
    return Fail(QStringLiteral("Please allow at least three seconds between Transitous searches."));
  if (mode < 0 || mode > 2)
    return Fail(QStringLiteral("Invalid departure or arrival option."));
  QDateTime time = QDateTime::currentDateTime();
  if (mode != 0)
  {
    time = QDateTime::fromString(dateTime.trimmed(), QStringLiteral("yyyy-MM-dd HH:mm"));
    if (!time.isValid())
      return Fail(QStringLiteral("Use YYYY-MM-DD HH:MM in your device's local time."));
  }

  m_provider = QStringLiteral("Transitous");
  QUrl url(QStringLiteral("https://api.transitous.org/api/v6/plan"));
  QUrlQuery query;
  query.addQueryItem("fromPlace", from);
  query.addQueryItem("toPlace", to);
  query.addQueryItem("time", time.toUTC().toString(Qt::ISODate));
  query.addQueryItem("arriveBy", mode == 2 ? "true" : "false");
  query.addQueryItem("numItineraries", "5");
  query.addQueryItem("maxItineraries", "8");
  query.addQueryItem("detailedLegs", "true");
  query.addQueryItem("detailedTransfers", "true");
  query.addQueryItem("timeout", "15");
  query.addQueryItem("numLegAlternatives", "3");
  ApplyPreferences(query);
  url.setQuery(query);
  Fetch(url, mode, false);
}

void TransitPlanner::setHereAllowed(bool allowed)
{
  if (busy()) return;
  m_hereAllowed = allowed;
  QSettings(TransitSettingsFile(), QSettings::IniFormat).setValue("hereAllowed", allowed);
  emit changed();
}

namespace
{
using namespace Sailfish::Secrets;
// Standalone Sailfish secrets cannot be overwritten. Only the active slot
// number goes in preferences. Slot zero is the original AtlasFish key.
bool HereSlot()
{
  return QSettings(TransitSettingsFile(), QSettings::IniFormat).value("hereSlot", false).toBool();
}

Secret::Identifier HereSecretId(bool slot)
{
  return Secret::Identifier(slot ? QStringLiteral("app.atlasfish.atlasfish.here-api-key-next")
                                 : QStringLiteral("app.atlasfish.atlasfish.here-api-key"),
                            QString(), SecretManager::DefaultStoragePluginName);
}

using SecretCompletion = std::function<void(Result const &)>;

bool SlotRemoved(Result const & result)
{
  return result.code() == Result::Succeeded || result.errorCode() == Result::InvalidSecretError;
}

void RemoveSlot(QObject * owner, SecretManager * manager, bool slot, bool interactive, SecretCompletion done)
{
  auto * req = new DeleteSecretRequest(owner);
  req->setManager(manager);
  req->setIdentifier(HereSecretId(slot));
  req->setUserInteractionMode(interactive ? SecretManager::SystemInteraction : SecretManager::PreventInteraction);
  QObject::connect(req, &Request::statusChanged, owner, [req, done] {
    if (req->status() != Request::Finished) return;
    auto const result = req->result();
    req->deleteLater();
    done(result);
  });
  req->startRequest();
}

void WriteSlot(QObject * owner, SecretManager * manager, bool slot, QString const & key,
               bool replaceInactive, SecretCompletion done)
{
  auto * req = new StoreSecretRequest(owner);
  Secret secret{HereSecretId(slot)};
  secret.setType(Secret::TypeBlob);
  secret.setData(key.toUtf8());
  req->setManager(manager);
  req->setSecretStorageType(StoreSecretRequest::StandaloneDeviceLockSecret);
  req->setDeviceLockUnlockSemantic(SecretManager::DeviceLockKeepUnlocked);
  req->setAccessControlMode(SecretManager::OwnerOnlyMode);
  req->setEncryptionPluginName(SecretManager::DefaultEncryptionPluginName);
  req->setUserInteractionMode(SecretManager::SystemInteraction);
  req->setSecret(secret);
  QObject::connect(req, &Request::statusChanged, owner, [=] {
    if (req->status() != Request::Finished) return;
    auto const result = req->result();
    req->deleteLater();
    if (replaceInactive && result.errorCode() == Result::SecretAlreadyExistsError && HereSlot() != slot)
    {
      RemoveSlot(owner, manager, slot, true, [=](Result const & removal) {
        if (SlotRemoved(removal) && HereSlot() != slot)
          WriteSlot(owner, manager, slot, key, false, done);
        else
          done(SlotRemoved(removal) ? result : removal);
      });
      return;
    }
    done(result);
  });
  req->startRequest();
}
}  // namespace

void TransitPlanner::loadHereKey(bool allowInteraction)
{
  using namespace Sailfish::Secrets;
  if (m_credentialBusy || busy() || !m_hereKey.isEmpty()) return;
  if (!m_secretManager) m_secretManager = new SecretManager(this);
  auto * req = new StoredSecretRequest(this);
  req->setManager(m_secretManager);
  req->setIdentifier(HereSecretId(HereSlot()));
  req->setUserInteractionMode(allowInteraction ? SecretManager::SystemInteraction : SecretManager::PreventInteraction);
  m_credentialBusy = true;
  m_credentialMessage = QStringLiteral("Checking secure storage…");
  emit changed();
  connect(req, &Request::statusChanged, this, [this, req, allowInteraction] {
    if (req->status() != Request::Finished) return;
    m_credentialBusy = false;
    if (req->result().code() == Result::Succeeded)
    {
      auto const key = QString::fromUtf8(req->secret().data());
      if (QRegularExpression(QStringLiteral("^[A-Za-z0-9_-]{12,256}$")).match(key).hasMatch()) m_hereKey = key;
      m_credentialMessage = m_hereKey.isEmpty() ? QStringLiteral("No valid stored key.") : QStringLiteral("Key loaded from secure storage.");
    }
    else m_credentialMessage = allowInteraction ? QStringLiteral("Could not retrieve a stored key. Save a key or check device lock permissions.") : QString();
    req->deleteLater();
    emit changed();
  });
  req->startRequest();
}

bool TransitPlanner::storeHereKey(QString const & value)
{
  using namespace Sailfish::Secrets;
  if (m_credentialBusy || busy()) return false;
  auto const key = value.trimmed();
  if (!QRegularExpression(QStringLiteral("^[A-Za-z0-9_-]{12,256}$")).match(key).hasMatch()) return false;
  if (key == m_hereKey)
  {
    m_credentialMessage = QStringLiteral("This key is already saved.");
    emit changed();
    return true;
  }
  if (!m_secretManager) m_secretManager = new SecretManager(this);
  m_credentialBusy = true;
  m_credentialMessage = QStringLiteral("Saving securely…");
  emit changed();
  bool const old = HereSlot();
  auto const finish = [this, old, key](bool slot, Result const & result) {
    if (result.code() != Result::Succeeded)
    {
      return FinishCredential(QStringLiteral("Could not save the HERE key. Sailfish Secrets error %1.")
                                  .arg(static_cast<int>(result.errorCode())));
    }

    if (slot == old)
    {
      m_hereKey = key;
      return FinishCredential(QStringLiteral("Key saved in secure storage."));
    }

    QSettings settings(TransitSettingsFile(), QSettings::IniFormat);
    settings.setValue("hereSlot", slot);
    settings.sync();
    if (settings.status() != QSettings::NoError)
    {
      settings.setValue("hereSlot", old);
      return RemoveSlot(this, m_secretManager, slot, false, [this](Result const & removal) {
        FinishCredential(SlotRemoved(removal) ? QStringLiteral("Could not switch keys. The previous key is unchanged.")
                                             : QStringLiteral("Could not switch keys or clean up the new record."));
      });
    }
    m_hereKey = key;
    emit changed();
    RemoveSlot(this, m_secretManager, old, false, [this](Result const & removal) {
      FinishCredential(SlotRemoved(removal) ? QStringLiteral("Key saved in secure storage.")
                                           : QStringLiteral("Key saved. The inactive key could not be removed."));
    });
  };
  WriteSlot(this, m_secretManager, !old, key, true, [this, old, key, finish](Result const & result) {
    bool const inactiveBlocked = result.errorCode() == Result::PermissionsError ||
                                 result.errorCode() == Result::SecretAlreadyExistsError;
    if (inactiveBlocked && m_hereKey.isEmpty() && HereSlot() == old)
    {
      // A standalone store fails if the slot already exists. With cleanup
      // disabled it can only fill an empty slot, even if a key could not load.
      return WriteSlot(this, m_secretManager, old, key, false,
                       [old, finish](Result const & fallback) { finish(old, fallback); });
    }
    finish(!old, result);
  });
  return true;
}

void TransitPlanner::FinishCredential(QString const & message)
{
  m_credentialMessage = message;
  m_credentialBusy = false;
  emit changed();
}

void TransitPlanner::forgetHereKey()
{
  using namespace Sailfish::Secrets;
  if (m_credentialBusy || busy()) return;
  if (!m_secretManager) m_secretManager = new SecretManager(this);
  m_credentialBusy = true;
  m_credentialMessage = QStringLiteral("Removing stored key…");
  emit changed();
  bool const active = HereSlot();
  RemoveSlot(this, m_secretManager, active, true, [this, active](Result const & removal) {
    if (!SlotRemoved(removal))
      return FinishCredential(QStringLiteral("Could not remove the key from secure storage."));
    m_hereKey.clear();
    emit changed();
    RemoveSlot(this, m_secretManager, !active, true, [this](Result const & cleanup) {
      FinishCredential(SlotRemoved(cleanup) ? QStringLiteral("Key removed.")
                               : QStringLiteral("Active key removed. Retry to remove the inactive key."));
    });
  });
}

void TransitPlanner::requestHere(QVariantList const & endpoints, int mode, QString const & dateTime,
                                 QString const & apiKey)
{
  if (busy()) return;
  m_error.clear(); m_itineraries.clear(); m_refreshed.clear();
  if (endpoints.size() != 2 || mode < 0 || mode > 2)
    return Fail(QStringLiteral("Choose two locations and a valid journey time."));
  auto const from = TransitEndpoint(endpoints.at(0)), to = TransitEndpoint(endpoints.at(1));
  if (from.isEmpty() || to.isEmpty() || from == to)
    return Fail(QStringLiteral("Choose two different, valid locations."));
  if (requestOfflineNetwork()) return;
  if (!m_hereAllowed) return Fail(QStringLiteral("Enable use of your HERE plan in service settings first."));
  QString const key = m_hereKey;
  Q_UNUSED(apiKey);
  static QRegularExpression const keyRx(QStringLiteral("^[A-Za-z0-9_-]{12,256}$"));
  if (!keyRx.match(key).hasMatch()) return Fail(QStringLiteral("Enter a valid HERE API key."));
  if (!QSslSocket::supportsSsl()) return Fail(QStringLiteral("HTTPS unavailable."));
  if (m_lastHereSearch.isValid() && m_lastHereSearch.elapsed() < 3000)
    return Fail(QStringLiteral("Allow three seconds between HERE searches."));
  QDateTime time = QDateTime::currentDateTime();
  if (mode != 0)
  {
    time = QDateTime::fromString(dateTime.trimmed(), QStringLiteral("yyyy-MM-dd HH:mm"));
    if (!time.isValid()) return Fail(QStringLiteral("Use YYYY-MM-DD HH:MM."));
  }
  if (m_preferences.value("scheduledOnly").toBool())
    return Fail(QStringLiteral("HERE cannot guarantee timetable-only planning. Disable that preference or use Transitous."));
  m_provider = QStringLiteral("HERE");
  QUrl url(QStringLiteral("https://transit.router.hereapi.com/v8/routes"));
  QUrlQuery query;
  query.addQueryItem("origin", from);
  query.addQueryItem("destination", to);
  query.addQueryItem(mode == 2 ? "arrivalTime" : "departureTime", time.toUTC().toString(Qt::ISODate));
  query.addQueryItem("alternatives", "5");
  // Map common preferences to HERE's documented routing parameters. Do not silently
  // claim that its API supports the Transitous-only scheduled/extra-transfer settings.
  QStringList modes;
  for (auto const & value : m_preferences.value("modes").toList())
  {
    auto const mode = value.toString();
    if (mode == "SUBWAY") modes.append("subway");
    else if (mode == "SUBURBAN" || mode == "REGIONAL_RAIL" || mode == "LONG_DISTANCE" || mode == "HIGHSPEED_RAIL" || mode == "NIGHT_RAIL")
      modes << "cityTrain" << "regionalTrain" << "interRegionalTrain" << "intercityTrain" << "highSpeedTrain";
    else if (mode == "BUS" || mode == "COACH") modes << "bus" << "busRapid" << "privateBus";
    else if (mode == "TRAM") modes << "lightRail" << "monorail";
    else if (mode == "FERRY") modes.append("ferry");
    else if (mode == "FUNICULAR" || mode == "AERIAL_LIFT" || mode == "OTHER") modes << "inclined" << "aerial";
  }
  modes.removeDuplicates();
  if (!modes.isEmpty()) query.addQueryItem("modes", modes.join(','));
  if (m_preferences.value("direct").toBool()) query.addQueryItem("changes", "0");
  int const walkLimit = m_preferences.value("walkLimit").toInt();
  if (walkLimit > 0)
  {
    query.addQueryItem("pedestrian[speed]", "1");
    query.addQueryItem("pedestrian[maxDistance]", QString::number(walkLimit * 60));
  }
  if (m_preferences.value("accessible").toBool()) query.addQueryItem("accessibility", "wheelchair");
  query.addQueryItem("lang", "en-GB");
  query.addQueryItem("return", "intermediate,polyline,actions,travelSummary,incidents");
  query.addQueryItem("apiKey", m_hereKey);
  url.setQuery(query);
  Fetch(url, mode, false, true);
}

void TransitPlanner::requestRegional(QString const & provider, QVariantList const & endpoints, int mode, QString const & dateTime)
{
  if (busy()) return;
  m_error.clear(); m_itineraries.clear(); m_refreshed.clear();
  bool const london=provider=="TfL";
  if ((!london && provider!="TMB") || endpoints.size()!=2 || mode<0 || mode>2) return Fail(QStringLiteral("Choose two valid route endpoints."));
  auto const from=TransitEndpoint(endpoints.at(0)), to=TransitEndpoint(endpoints.at(1));
  if (from.isEmpty() || to.isEmpty() || from==to) return Fail(QStringLiteral("Choose two different locations."));
  if (requestOfflineNetwork()) return;
  if (!QSslSocket::supportsSsl()) return Fail(QStringLiteral("HTTPS unavailable."));
  if (m_lastRequest.isValid() && m_lastRequest.elapsed()<3000) return Fail(QStringLiteral("Allow three seconds between searches."));
  QDateTime time=mode==0?QDateTime::currentDateTime():QDateTime::fromString(dateTime.trimmed(),QStringLiteral("yyyy-MM-dd HH:mm"));
  if (!time.isValid()) return Fail(QStringLiteral("Choose a valid date and time."));
  time=time.toTimeZone(QTimeZone(london?"Europe/London":"Europe/Madrid"));
  if (m_preferences.value("scheduledOnly").toBool() || m_preferences.value("extraTransfer").toInt()>0)
    return Fail(QStringLiteral("This adapter cannot guarantee timetable-only or extra-transfer-time preferences. Use Transitous or adjust preferences."));
  if (!london && m_preferences.value("accessible").toBool()) return Fail(QStringLiteral("Accessibility cannot yet be verified through this adapter."));
  QUrl url(london?QStringLiteral("https://api.tfl.gov.uk/Journey/JourneyResults/")+from+QStringLiteral("/to/")+to:
      QStringLiteral("https://api.tmb.cat/v1/planner/plan"));
  QUrlQuery query;
  QStringList modes;
  auto const wantedModes=m_preferences.value("modes").toList();
  for(auto const & v:wantedModes)
  {
    auto const k=v.toString();
    if(k=="SUBWAY") modes.append(london?"tube":"SUBWAY");
    else if(k=="SUBURBAN" || k=="REGIONAL_RAIL" || k=="LONG_DISTANCE" || k=="HIGHSPEED_RAIL" || k=="NIGHT_RAIL") { if(london) modes<<"overground"<<"train"<<"elizabeth-line"; else modes<<"RAIL"; }
    else if(k=="BUS" || k=="COACH") modes.append(london?"bus":"BUS");
    else if(k=="TRAM") { if(london) modes<<"tram"<<"dlr"; else modes<<"TRAM"; }
    else if(k=="FERRY") modes.append(london?"river-bus":"FERRY");
    else if(k=="AERIAL_LIFT") modes.append(london?"cable-car":"GONDOLA");
    else if(k=="FUNICULAR" && !london) modes.append("FUNICULAR");
  }
  modes.removeDuplicates();
  if(wantedModes.size()>=13) modes.clear();
  else if(!wantedModes.isEmpty() && modes.isEmpty()) return Fail(QStringLiteral("None of the selected modes are supported by this adapter."));
  if(london)
  {
    query.addQueryItem("date",time.toString("yyyyMMdd")); query.addQueryItem("time",time.toString("HHmm"));
    query.addQueryItem("timeIs",mode==2?"Arriving":"Departing");
    int const rank=m_preferences.value("rank").toInt();
    query.addQueryItem("journeyPreference",rank==1?"leastwalking":rank==2?"leastinterchange":"leasttime");
    if(!modes.isEmpty()) query.addQueryItem("mode",modes.join(','));
    if(m_preferences.value("accessible").toBool()) query.addQueryItem("accessibilityPreference","stepFreeToVehicle");
    auto const key=sessionCredential("tfl"); if(!key.isEmpty()) query.addQueryItem("app_key",key);
  }
  else
  {
    auto const id=sessionCredential("tmbId"), key=sessionCredential("tmbKey");
    if(id.isEmpty() || key.isEmpty()) return Fail(QStringLiteral("Set the TMB application ID and key in Provider settings."));
    query.addQueryItem("fromPlace",from); query.addQueryItem("toPlace",to);
    query.addQueryItem("date",time.toString("MM-dd-yyyy")); query.addQueryItem("time",QLocale::c().toString(time.time(),"h:mm ap").remove(QLatin1Char(' ')).toLower());
    query.addQueryItem("arriveBy",mode==2?"true":"false");
    if(modes.isEmpty()) modes<<"TRANSIT";
    modes<<"WALK"; query.addQueryItem("mode",modes.join(','));
    query.addQueryItem("showIntermediateStops","true");
    int const walk=m_preferences.value("walkLimit").toInt(); if(walk>0) query.addQueryItem("maxWalkDistance",QString::number(walk*60));
    query.addQueryItem("app_id",id); query.addQueryItem("app_key",key);
  }
  m_provider=provider; url.setQuery(query); Fetch(url,mode,false);
}

void TransitPlanner::refresh(QString const & itineraryId)
{
  if (busy()) return;
  m_error.clear();
  m_refreshed.clear();
  if (itineraryId.isEmpty() || itineraryId.size() > 15000)
    return Fail(QStringLiteral("This provider did not return a usable itinerary ID. Replan instead."));
  if (!QSslSocket::supportsSsl())
    return Fail(QStringLiteral("HTTPS unavailable."));
  if (m_lastRequest.isValid() && m_lastRequest.elapsed() < 10000)
    return Fail(QStringLiteral("Allow ten seconds between refreshes."));
  QUrl url(QStringLiteral("https://api.transitous.org/api/v6/refresh-itinerary"));
  QUrlQuery query;
  query.addQueryItem("itineraryId", itineraryId);
  query.addQueryItem("numLegAlternatives", "3");
  query.addQueryItem("detailedLegs", "true");
  query.addQueryItem("detailedTransfers", "true");
  url.setQuery(query);
  Fetch(url, 0, true);
}

void TransitPlanner::Fetch(QUrl const & url, int mode, bool refreshing, bool here, bool board)
{
  QString const selectedProvider = here ? QStringLiteral("HERE") : (board || refreshing) ? QStringLiteral("Transitous") : m_provider;
  QNetworkRequest request(url);
  request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
  request.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
  request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
  request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
  request.setRawHeader("User-Agent", selectedProvider == "Transitous" ? QByteArray("AtlasFish/1.0.10 (+") + QByteArray(kTransitousContact) + ")" : QByteArray("AtlasFish/1.0.10"));
  request.setRawHeader("Accept", "application/json");
  // Do not accept TLS errors or forward location to another host.
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
  request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
#elif QT_VERSION >= QT_VERSION_CHECK(5, 6, 0)
  request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
#endif
  m_body.clear();
  m_lastTiming.clear();
  if (selectedProvider == "Transitous") m_lastTransitousSearch.start();
  else if (selectedProvider == "HERE") m_lastHereSearch.start();
  m_lastRequest.start();
  auto * reply = m_network.get(request);
  m_reply = reply;
  reply->setReadBufferSize(kMaxBody);
  connect(reply, &QNetworkReply::readyRead, this, [this, reply]
  {
    if (m_reply.data() != reply) return;
    m_body += reply->readAll();
    if (m_body.size() > kMaxBody)
    {
      cancel();
      Fail(QStringLiteral("Transit response exceeds the response size limit."));
    }
  });
  QTimer::singleShot(25000, this, [this, guard = QPointer<QNetworkReply>(reply), selectedProvider, refreshing, board]
  {
    if (guard && m_reply.data() == guard.data())
    {
      m_lastTiming = QStringLiteral("%1: request timed out after %2 ms").arg(selectedProvider).arg(m_lastRequest.elapsed());
      auto * timedOut = m_reply.data();
      m_reply.clear();
      QObject::disconnect(timedOut, nullptr, this, nullptr);
      timedOut->abort(); timedOut->deleteLater(); m_body.clear();
      if (!refreshing && !board && networkOffline()) BeginNetworkFallback();
      else Fail(QStringLiteral("%1 timed out. Try again later.").arg(selectedProvider));
    }
  });
  connect(reply, &QNetworkReply::finished, this, [this, reply, mode, refreshing, here, board, selectedProvider]
  {
    if (m_reply.data() != reply) return;
    m_reply.clear();
    m_body += reply->readAll();
    int const status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    auto const networkError = reply->error();
    qint64 const networkMs = m_lastRequest.elapsed();
    m_lastTiming = QStringLiteral("%1: network + server %2 ms; HTTP %3").arg(selectedProvider).arg(networkMs).arg(status);
    QElapsedTimer processing; processing.start();
    reply->deleteLater();
    if (m_body.size() > kMaxBody)
    {
      m_body.clear();
      return Fail(QStringLiteral("Transit response is too large."));
    }
    if (status != 200 || networkError != QNetworkReply::NoError)
    {
      m_body.clear();
      // Only a transport failure with an OS disconnection indication triggers
      // untimed routing. Never hide HTTP, authentication, certificate or parse errors.
      bool const connectionFailure = networkError == QNetworkReply::TemporaryNetworkFailureError ||
          networkError == QNetworkReply::NetworkSessionFailedError || networkError == QNetworkReply::HostNotFoundError ||
          networkError == QNetworkReply::TimeoutError || networkError == QNetworkReply::ConnectionRefusedError ||
          networkError == QNetworkReply::RemoteHostClosedError || networkError == QNetworkReply::UnknownNetworkError;
      if (!refreshing && !board && status == 0 && connectionFailure &&
          (networkOffline() || networkError == QNetworkReply::NetworkSessionFailedError || networkError == QNetworkReply::TemporaryNetworkFailureError))
      { BeginNetworkFallback(); return; }
      // Do not expose URLs or contact details in error logs.
      QString const provider = selectedProvider;
      return Fail(status > 0 ? QStringLiteral("%1 returned HTTP %2.").arg(provider).arg(status)
                             : QStringLiteral("%1 connection failed. Check Internet and HTTPS.").arg(provider));
    }
    QJsonParseError parseError;
    auto const document = QJsonDocument::fromJson(m_body, &parseError);
    m_lastTiming += QStringLiteral("; JSON %1 ms").arg(processing.elapsed());
    m_body.clear();
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
      return Fail(QStringLiteral("Unexpected transit response."));
    if (board)
    {
      auto const obj = document.object();
      if (!obj.value("stopTimes").isArray()) return Fail(QStringLiteral("Unexpected departure board response."));
      auto const name = TransitText(obj.value("place").toObject(), "name");
      if (!name.isEmpty()) m_boardName = name;
      for (auto const & value : obj.value("stopTimes").toArray())
      {
        if (m_departureRows.size() >= 100) break;
        auto const event = value.toObject();
        auto const stop = TransitStop(event.value("place").toObject());
        if (stop.value("departureEpoch").toLongLong() <= 0) continue;
        auto line = TransitText(event, "displayName");
        if (line.isEmpty()) line = TransitText(event, "routeShortName");
        if (line.isEmpty()) line = TransitText(event, "routeLongName");
        auto const tripTo = event.value("tripTo").toObject();
        auto headsign = TransitText(event, "headsign");
        if (headsign.isEmpty()) headsign = TransitText(tripTo, "name");
        m_departureRows.append(QVariantMap{{"stop", stop}, {"line", line}, {"headsign", headsign},
             {"mode", TransitModeName(TransitText(event,"mode"))}, {"tripId", event.value("tripId").toString()},
             {"realTime", event.value("realTime").toBool()},
             {"cancelled", event.value("cancelled").toBool() || event.value("tripCancelled").toBool()}});
      }
      m_boardUpdated = QDateTime::currentMSecsSinceEpoch();
      emit changed(); return;
    }
    if (refreshing)
    {
      QJsonArray single;
      single.append(document.object());
      auto const parsed = TransitParse(single, false);
      if (parsed.isEmpty())
        return Fail(QStringLiteral("The service could not refresh this itinerary. Replan if needed."));
      m_refreshed = parsed.first().toMap();
      emit changed();
      return;
    }
    if (here)
    {
      if (!document.object().value("routes").isArray()) return Fail(QStringLiteral("Unexpected HERE response."));
      m_itineraries = HereParse(document.object().value("routes").toArray(), mode == 2);
      for (auto & value : m_itineraries)
      {
        auto j = value.toMap();
        j["accessibilityRequested"] = m_preferences.value("accessible").toBool();
        value = j;
      }
      RankItineraries();
      if (m_itineraries.isEmpty()) m_error = QStringLiteral("HERE returned no usable transit journeys.");
      emit changed();
      return;
    }
    if (selectedProvider == "TfL" || selectedProvider == "TMB")
    {
      bool const london = selectedProvider == "TfL";
      auto const raw = london ? document.object().value("journeys") : document.object().value("plan").toObject().value("itineraries");
      if (!raw.isArray()) return Fail(QStringLiteral("%1 returned no recognised journey list. Check endpoints, credentials and provider coverage.").arg(selectedProvider));
      m_itineraries = london ? LondonParse(raw.toArray(), mode==2) : TransitParse(raw.toArray(),mode==2,false,true);
      QVariantList filtered;
      for (auto const & value : m_itineraries)
      {
        auto j=value.toMap();
        if (m_preferences.value("direct").toBool() && j.value("transfers").toInt()>0) continue;
        int const cap=m_preferences.value("walkLimit").toInt(); bool allowed=true;
        for (auto const & l:j.value("legs").toList())
          if(cap>0 && l.toMap().value("walk").toBool() && l.toMap().value("minutes").toInt()>cap) allowed=false;
        if(allowed) filtered.append(j);
      }
      m_itineraries=filtered;
    }
    else
    {
      if (!document.object().value("itineraries").isArray()) return Fail(QStringLiteral("Unexpected transit response."));
      m_itineraries = TransitParse(document.object().value("itineraries").toArray(), mode == 2);
    }
    for (auto & value : m_itineraries)
    {
      auto j = value.toMap();
      j["accessibilityRequested"] = m_preferences.value("accessible").toBool();
      j["scheduledOnly"] = m_preferences.value("scheduledOnly").toBool();
      value = j;
    }
    RankItineraries();
    if (m_itineraries.isEmpty())
      m_error = QStringLiteral("No usable public transport journeys returned. Try a different time or destination.");
    emit changed();
  });
  emit changed();
}
}  // namespace sailfish
