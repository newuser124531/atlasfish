#pragma once

#include <QHash>
#include <QVariantList>
#include <QVariantMap>

namespace sailfish
{
namespace review
{
// A public subject is built by PlacePage from CoMaps feature data only.
struct Place
{
  QString name;
  double lat = 0, lon = 0;
  int radius = 0;
  bool valid() const { return !name.isEmpty(); }
};
struct Summary
{
  double stars = 0;
  int count = 0;
  bool operator==(Summary const & other) const { return stars == other.stars && count == other.count; }
};
// Index by coordinates first, so most misses require no name conversion or normalization.
using Index = QHash<quint64, QHash<QString, Summary>>;
Place parse(QString const & sub, bool allowUnnamed = false);
quint64 locationKey(double lat, double lon);
bool matches(Place const & a, Place const & b);
QString textKey(QString const & s);
bool signature(QString const & value);
bool identity(QString const & value);
bool appendPage(QByteArray const & data, QString const & subject, QString const & did,
                QVariantMap & versions, int & received);
QVariantList newest(QVariantMap const & versions);
Summary summary(QVariantList const & rows);
inline bool accepts(double stars, int minimum) { return !minimum || stars >= minimum; }

// Private drafts are independent of the evictable, public snapshot store.
class Store
{
public:
  explicit Store(QString const & path);
  bool save(QVariantMap const & draft);
  bool discard(QString const & sub);
  QVariantMap draft(QString const & sub) const;
  QVariantList drafts() const;
  bool replace(QString const & sub, QVariantList const & rows, qint64 now,
               QVariantMap const & confirmation = {});
  bool awaiting(QString const & sub, QVariantList const & rows, qint64 now) const;
  QVariantList reconcile(QString const & did, QVariantList const & rows, qint64 now) const;
  bool clear();
  QVariantMap snapshot(QString const & sub) const;
  Index ratings() const;
  static bool fresh(QVariantMap const & record, qint64 now);

private:
  void loadSnapshots();
  bool commitSnapshots(QVariantMap const & files);
  void removeUnusedSnapshots() const;
  QString m_root;
  QVariantMap m_cache, m_drafts, m_files;
  bool m_draftsValid = true;
};
}
}
