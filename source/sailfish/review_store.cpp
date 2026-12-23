#include "sailfish/review_store.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>
#include <QVector>
#include <algorithm>
#include <cmath>

namespace sailfish
{
namespace review
{
namespace
{
constexpr int kCacheBytes = 3 * 1024 * 1024;
constexpr int kDraftBytes = 8 * 1024 * 1024;
constexpr int kMaxSnapshots = 96;
constexpr int kSnapshotIndexBytes = 1024 * 1024;
QByteArray encode(QVariantMap const & map)
{
  return QJsonDocument(QJsonObject::fromVariantMap(map)).toJson(QJsonDocument::Compact);
}
bool read(QString const & path, int limit, QVariantMap & map)
{
  QFile input(path);
  if (!input.exists()) return true;
  if (!input.open(QIODevice::ReadOnly) || input.size() > limit) return false;
  auto doc = QJsonDocument::fromJson(input.readAll());
  if (!doc.isObject()) return false;
  map = doc.object().toVariantMap();
  return true;
}
bool write(QString const & path, QByteArray const & data)
{
  QSaveFile out(path);
  return out.open(QIODevice::WriteOnly) && out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
      && out.write(data) == data.size() && out.commit();
}
qint64 timeOf(QVariant const & row) { return row.toMap().value("time").toLongLong(); }

bool snapshotFile(QString const & name)
{
  static QRegularExpression const pattern("^snapshot-[0-9a-f-]{36}\\.json\\z");
  return pattern.match(name).hasMatch();
}
}

QString textKey(QString const & s)
{
  QString name = s.normalized(QString::NormalizationForm_D).toCaseFolded();
  static QRegularExpression const separators("[\\p{M}\\p{P}\\s]+");
  return name.remove(separators);
}

Place parse(QString const & sub, bool allowUnnamed)
{
  static QRegularExpression const pattern("^geo:(-?[0-9]+(?:\\.[0-9]+)?),(-?[0-9]+(?:\\.[0-9]+)?)(?:\\?([^#]+))?\\z");
  if (sub.size() > 2048 || !QUrl(sub, QUrl::StrictMode).isValid()) return {};
  auto const m = pattern.match(sub);
  if (!m.hasMatch()) return {};
  // Form-encoded names use plus for spaces. An encoded %2B is a literal plus.
  QUrlQuery query(m.captured(3).replace('+', "%20"));
  auto names = query.allQueryItemValues("q", QUrl::FullyDecoded);
  auto radii = query.allQueryItemValues("u", QUrl::FullyDecoded);
  if ((!allowUnnamed && names.size() != 1) || names.size() > 1 || radii.size() > 1) return {};
  bool ok = true;
  int radius = radii.isEmpty() ? 0 : radii.front().toInt(&ok);
  double lat = m.captured(1).toDouble(), lon = m.captured(2).toDouble();
  QString name = names.value(0).trimmed();
  if (allowUnnamed && names.isEmpty()) name = m.captured(1) + ", " + m.captured(2);
  if (!ok || radius < 0 || radius > 10000 || std::abs(lat) > 90 || std::abs(lon) > 180 ||
      name.contains(QChar::ReplacementCharacter) || textKey(name).isEmpty()) return {};
  return {name, lat, lon, radius};
}

quint64 locationKey(double lat, double lon)
{
  // The public geo URI uses six decimal places. Preserve both signed coordinates.
  return (quint64(quint32(qRound64(lat * 1e6))) << 32) | quint32(qRound64(lon * 1e6));
}

bool matches(Place const & a, Place const & b)
{
  if (!a.valid() || !b.valid() || textKey(a.name) != textKey(b.name)) return false;
  double const dx = std::remainder(a.lon - b.lon, 360.0) * std::cos((a.lat + b.lat) * 0.00872664626);
  // Never accept a city-wide uncertainty circle as evidence of a branch match.
  double const distance = 111195.0 * std::hypot(a.lat - b.lat, dx);
  return distance <= std::min(12, a.radius + b.radius) + 0.02;
}

bool identity(QString const & value)
{
  static QRegularExpression const pattern("^did:(?:plc|web):[A-Za-z0-9._:%-]{1,256}\\z");
  return pattern.match(value).hasMatch();
}
bool signature(QString const & value)
{
  static QRegularExpression const pattern("^[a-zA-Z0-9_-]{43,256}\\z");
  return pattern.match(value).hasMatch();
}

bool appendPage(QByteArray const & data, QString const & subject, QString const & did,
                QVariantMap & versions, int & received)
{
  auto const response = QJsonDocument::fromJson(data).object();
  auto const list = response.value("reviews");
  if (!list.isArray()) return false;
  auto const issuers = response.value("issuers").toObject();
  auto const target = parse(subject);
  received = list.toArray().size();
  for (auto const & item : list.toArray())
  {
    auto const envelope = item.toObject();
    auto const p = envelope.value("payload").toObject();
    QString const owner = envelope.value("did").toString();
    QString const issuer = envelope.value("kid").toString();
    QString const sig = envelope.value("signature").toString();
    QString const action = p.value("action").toString();
    QString sub = p.value("sub").toString(), root = sig;
    if (!signature(sig) || sub.isEmpty() || issuer.size() > 2048) return false;
    // The DID query includes bound keys. The review may predate the binding;
    // the issuer aggregate identifies its current owner.
    auto const bound = issuer.isEmpty() ? QString() : issuers.value(issuer).toObject().value("did").toString();
    if (!did.isEmpty() && (bound.isEmpty() ? owner : bound) != did) return false;
    if (!owner.isEmpty() && !identity(owner) && (did.isEmpty() || bound != did)) return false;
    if (action == "edit" || action == "delete")
    {
      if (!sub.startsWith("urn:maresi:") || !signature(sub.mid(11))) return false;
      root = sub.mid(11);
      sub = envelope.value("original_sub").toString();
      if (sub.isEmpty()) return false;
    }
    else if (!action.isEmpty()) continue;
    auto const place = parse(sub, !did.isEmpty());
    QString title = place.name;
    if (!place.valid())
    {
      QUrl const url(sub, QUrl::StrictMode);
      if (did.isEmpty())
      {
        // Coordinate-only subjects cannot be matched confidently to a place.
        if (!sub.startsWith("geo:") || !QUrlQuery(url).hasQueryItem("q")) continue;
        return false;
      }
      if (sub.size() > 2048 || !url.isValid() || url.isRelative() || sub.startsWith("geo:")) continue;
      title = url.toDisplayString(QUrl::RemoveUserInfo | QUrl::RemoveQuery | QUrl::RemoveFragment);
    }
    if (!subject.isEmpty() && !matches(target, place)) continue;
    auto const rating = p.value("rating");
    bool const rated = !rating.isUndefined() && !rating.isNull();
    int const raw = rating.toInt(-1);
    QString const opinion = p.value("opinion").toString();
    auto const meta = p.value("metadata").toObject();
    QString const author = meta.value("nickname").toString();
    auto const license = meta.value("license").toString("CC-BY-4.0");
    if (license != "CC-BY-4.0" && license != "CC-BY-SA-4.0" && license != "CC-BY-SA-3.0")
    {
      if (!did.isEmpty()) continue;
      return false;
    }
    auto const stamp = p.value("iat").toDouble();
    if (stamp < 1 || stamp > 32503680000.0 || std::floor(stamp) != stamp ||
        (rated && (raw < 0 || raw > 100)) || (!rated && opinion.isEmpty() && action != "delete") ||
        opinion.toUcs4().size() > 1000 || author.toUcs4().size() > 50 ||
        (p.contains("opinion") && !p.value("opinion").isNull() && !p.value("opinion").isString())) return false;
    auto old = versions.value(root).toMap();
    auto const epoch = static_cast<qint64>(stamp);
    if (!old.isEmpty() && (old.value("removed").toBool() || timeOf(old) > epoch ||
        (timeOf(old) == epoch && old.value("signature").toString() >= sig))) continue;
    versions[root] = QVariantMap{{"subject", sub}, {"name", title}, {"time", epoch},
      {"root", root}, {"signature", sig}, {"did", owner}, {"issuer", issuer}, {"author", author}, {"opinion", opinion},
      {"stars", rated ? 1.0 + raw / 25.0 : 0.0}, {"removed", action == "delete"},
      {"license", license}, {"mappable", parse(sub).valid() && std::abs(place.lat) < 85.1}};
  }
  return true;
}

QVariantList newest(QVariantMap const & versions)
{
  QVariantList rows;
  for (auto const & row : versions)
    if (!row.toMap().value("removed").toBool()) rows.append(row);
  std::stable_sort(rows.begin(), rows.end(), [](QVariant const & a, QVariant const & b) {
    return timeOf(a) > timeOf(b);
  });
  return rows;
}
Summary summary(QVariantList const & rows)
{
  int n = 0;
  qint64 sum = 0;
  for (auto const & row : rows)
  {
    double stars = row.toMap().value("stars").toDouble();
    if (stars >= 1 && stars <= 5) { sum += qRound(stars * 25); ++n; }
  }
  return {n ? double(sum) / (25.0 * n) : 0.0, rows.size()};
}

Store::Store(QString const & path) : m_root(path + "/")
{
  QDir().mkpath(path);
  QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
  m_draftsValid = read(m_root + "drafts.json", kDraftBytes, m_drafts);
  loadSnapshots();
}

void Store::loadSnapshots()
{
  auto const path = m_root + "snapshots.json";
  if (!QFile::exists(path))
  {
    read(m_root + "cache.json", kCacheBytes, m_cache);
    removeUnusedSnapshots();
    return;
  }
  QVariantMap index;
  if (!read(path, kSnapshotIndexBytes, index) || index.size() > kMaxSnapshots) return;
  int total = 0;
  for (auto it = index.constBegin(); it != index.constEnd(); ++it)
  {
    auto const entry = it->toMap();
    auto const name = entry.value("file").toString();
    auto const bytes = entry.value("bytes").toInt();
    QVariantMap record;
    if (!snapshotFile(name) || bytes <= 0 || bytes > kCacheBytes - total ||
        QFileInfo(m_root + name).size() != bytes || !read(m_root + name, bytes, record) || record.isEmpty()) continue;
    total += bytes;
    m_cache[it.key()] = record;
    m_files[it.key()] = entry;
  }
  removeUnusedSnapshots();
}

void Store::removeUnusedSnapshots() const
{
  QSet<QString> inUse;
  for (auto const & entry : m_files) inUse.insert(entry.toMap().value("file").toString());
  for (auto const & name : QDir(m_root).entryList({"snapshot-*.json"}, QDir::Files))
    if (snapshotFile(name) && !inUse.contains(name)) QFile::remove(m_root + name);
}

bool Store::commitSnapshots(QVariantMap const & files)
{
  auto const data = encode(files);
  if (data.size() > kSnapshotIndexBytes || !write(m_root + "snapshots.json", data)) return false;
  m_files = files;
  QFile::remove(m_root + "cache.json");
  removeUnusedSnapshots();
  return true;
}
bool Store::save(QVariantMap const & draft)
{
  QString sub = draft.value("subject").toString();
  if (!m_draftsValid || !parse(sub).valid()) return false;
  auto copy = m_drafts;
  copy[sub] = draft;
  auto const data = encode(copy);
  if (data.size() > kDraftBytes || !write(m_root + "drafts.json", data)) return false;
  m_drafts = copy;
  return true;
}
bool Store::discard(QString const & sub)
{
  if (!m_draftsValid) return false;
  auto copy = m_drafts;
  if (!copy.remove(sub)) return true;
  if (!write(m_root + "drafts.json", encode(copy))) return false;
  m_drafts = copy;
  return true;
}
QVariantMap Store::draft(QString const & sub) const { return m_drafts.value(sub).toMap(); }
QVariantList Store::drafts() const { return newest(m_drafts); }

// A successful POST can reach the read replica later. Keep the acknowledgement
// across restarts and check it before using a snapshot to overwrite or re-post.
// Expiry lets subsequent changes by another client win even if we missed a version.
bool Store::awaiting(QString const & sub, QVariantList const & rows, qint64 now) const
{
  auto pending = snapshot(sub).value("pending").toMap();
  if (pending.isEmpty() || now - timeOf(pending) >= 86400) return false;
  bool const removed = pending.value("removed").toBool();
  for (auto const & item : rows)
  {
    auto row = item.toMap();
    if (row.value("root") == pending.value("root"))
      return removed || row.value("signature") != pending.value("signature");
  }
  return !removed;
}

QVariantList Store::reconcile(QString const & did, QVariantList const & rows, qint64 now) const
{
  auto result = rows;
  for (auto i = m_cache.constBegin(); i != m_cache.constEnd(); ++i)
  {
    auto pending = i.value().toMap().value("pending").toMap();
    if (pending.isEmpty() || pending.value("did") != did || !awaiting(i.key(), rows, now)) continue;
    for (auto r = result.begin(); r != result.end();)
      if (r->toMap().value("root") == pending.value("root")) r = result.erase(r);
      else ++r;
    if (!pending.value("removed").toBool()) result.prepend(pending);
  }
  std::stable_sort(result.begin(), result.end(), [](QVariant const & a, QVariant const & b) {
    return timeOf(a) > timeOf(b);
  });
  return result;
}

bool Store::replace(QString const & sub, QVariantList const & rows, qint64 now,
                    QVariantMap const & confirmation)
{
  if (!parse(sub).valid()) return false;
  auto next = m_cache;
  auto files = m_files;
  QVariantMap record{{"time", now}, {"rows", rows}};
  if (!confirmation.isEmpty()) record["pending"] = confirmation;
  next[sub] = record;
  files.remove(sub);

  // Serialize the new snapshot only. The first update also imports the old single-file cache.
  QMap<QString, QByteArray> pending;
  int bytes = 0;
  for (auto it = next.constBegin(); it != next.constEnd(); ++it)
  {
    auto const entry = files.value(it.key()).toMap();
    if (entry.isEmpty()) pending.insert(it.key(), encode(it->toMap()));
    bytes += entry.isEmpty() ? pending.value(it.key()).size() : entry.value("bytes").toInt();
  }
  if (pending.value(sub).size() > kCacheBytes) return false;
  if (next.size() > kMaxSnapshots || bytes > kCacheBytes)
  {
    auto order = next.keys();
    order.removeAll(sub);
    std::stable_sort(order.begin(), order.end(), [&next](QString const & a, QString const & b) {
      return timeOf(next.value(a)) < timeOf(next.value(b));
    });
    for (auto const & name : order)
    {
      if (next.size() <= kMaxSnapshots && bytes <= kCacheBytes) break;
      auto const entry = files.take(name).toMap();
      bytes -= entry.isEmpty() ? pending.take(name).size() : entry.value("bytes").toInt();
      next.remove(name);
    }
  }

  // Commit the index last. A failed write leaves every previously committed snapshot readable.
  for (auto it = pending.constBegin(); it != pending.constEnd(); ++it)
  {
    auto const name = "snapshot-" + QUuid::createUuid().toString().mid(1, 36) + ".json";
    if (!write(m_root + name, it.value())) { removeUnusedSnapshots(); return false; }
    files[it.key()] = QVariantMap{{"file", name}, {"bytes", it->size()}};
  }
  if (!commitSnapshots(files)) { removeUnusedSnapshots(); return false; }
  m_cache = next;
  return true;
}
bool Store::clear()
{
  if (!commitSnapshots({})) return false;
  m_cache.clear();
  return true;
}
QVariantMap Store::snapshot(QString const & sub) const { return m_cache.value(sub).toMap(); }
bool Store::fresh(QVariantMap const & record, qint64 now)
{
  auto const age = now - timeOf(record);
  return !record.isEmpty() && age >= 0 && age < 900;
}
Index Store::ratings() const
{
  Index result;
  for (auto i = m_cache.begin(); i != m_cache.end(); ++i)
  {
    auto p = parse(i.key());
    if (p.valid()) result[locationKey(p.lat, p.lon)].insert(textKey(p.name), summary(i.value().toMap().value("rows").toList()));
  }
  return result;
}
}
}
