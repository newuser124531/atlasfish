// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include "sailfish/maps_storage.hpp"

#include "sailfish/countries_model.hpp"
#include "sailfish/helpers.hpp"
#include "sailfish/offline_storage.hpp"

#include "map/framework.hpp"
#include "platform/platform.hpp"
#include "storage/storage.hpp"

#include <QDir>
#include <QStorageInfo>
#include <QVariantMap>
#include <algorithm>

namespace sailfish
{
namespace
{
using offline_storage::Kind;

QString CurrentPath(int storage)
{
  auto const kind = static_cast<Kind>(storage);
  if (kind == Kind::Maps)
    return QDir::cleanPath(QString::fromStdString(GetPlatform().WritableDir()));
  return offline_storage::ActivePath(kind);
}
}  // namespace

bool MapsStorage::s_moveFailed = false;

MapsStorage::MapsStorage(Framework & framework, QObject * parent) : QObject(parent), m_framework(framework) {}

bool MapsStorage::HasPendingMove()
{
  return offline_storage::HasPendingMove();
}

QString MapsStorage::ApplyPendingMove(std::function<void(double)> const & progress)
{
  s_moveFailed = !offline_storage::ApplyPendingMoves(progress);
  return offline_storage::ActivePath(Kind::Maps);
}

QVariantList MapsStorage::locations() const
{
  return locationsFor(Maps);
}

QVariantList MapsStorage::locationsFor(int storage) const
{
  if (storage < Maps || storage > Transit)
    return {};
  auto const kind = static_cast<Kind>(storage);
  auto const current = CurrentPath(storage);
  auto const phone = offline_storage::DefaultPath(kind);
  QVariantList result;
  auto const add = [&](QString const & path, QString const & name, QStorageInfo const & volume)
  {
    auto const details = volume.isReady() ?
        Localized("maps_storage_free_size", {FormatSize(volume.bytesAvailable()), FormatSize(volume.bytesTotal())}) :
        path;
    result.append(QVariantMap{{"path", path}, {"name", name}, {"details", details}, {"current", path == current}});
  };

  add(phone, Localized("maps_storage_internal"), QStorageInfo(QDir::homePath()));
  for (auto const & volume : QStorageInfo::mountedVolumes())
  {
    if (!volume.isValid() || !volume.isReady() || volume.isReadOnly() || !volume.rootPath().startsWith("/run/media/"))
      continue;
    auto const label = Localized("maps_storage_removable");
    auto const name = volume.name().isEmpty() ? label : label + " (" + volume.name() + ")";
    auto const path = kind == Kind::Maps ? volume.rootPath() + "/atlasfish"
                                         : offline_storage::Destination(kind, volume.rootPath());
    if (!path.isEmpty())
      add(path, name, volume);
  }
  if (std::none_of(result.cbegin(), result.cend(), [](QVariant const & item) { return item.toMap().value("current").toBool(); }))
    add(current, current, QStorageInfo(current));
  return result;
}

QString MapsStorage::downloadedSize() const
{
  auto const & storage = m_framework.GetStorage();
  return FormatSize(static_cast<qint64>(MapAttrs(storage, storage.GetRootId()).m_localMwmSize));
}

QString MapsStorage::currentName() const
{
  for (auto const & location : locations())
  {
    auto const map = location.toMap();
    if (map.value("current").toBool())
      return map.value("name").toString();
  }
  return CurrentPath(Maps);
}

bool MapsStorage::moveTo(QString const & path)
{
  return moveToLocation(Maps, path);
}

bool MapsStorage::moveToLocation(int storage, QString const & path)
{
  for (auto const & location : locationsFor(storage))
  {
    auto const choice = location.toMap();
    if (choice.value("path").toString() == path)
      return choice.value("current").toBool() || Schedule(storage, path);
  }
  return false;
}

bool MapsStorage::moveToFolder(int storage, QString const & folder)
{
  if (storage < Maps || storage > Transit)
    return false;
  auto const path = offline_storage::Destination(static_cast<Kind>(storage), folder);
  return !path.isEmpty() && (path == CurrentPath(storage) || Schedule(storage, path));
}

bool MapsStorage::Schedule(int storage, QString const & path)
{
  if (m_movePending || !offline_storage::ScheduleMove(static_cast<Kind>(storage), path))
    return false;
  m_movePending = true;
  emit changed();
  return true;
}
}  // namespace sailfish
