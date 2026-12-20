// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include "sailfish/maps_storage.hpp"

#include "sailfish/countries_model.hpp"
#include "sailfish/helpers.hpp"
#include "sailfish/offline_storage.hpp"

#include "map/framework.hpp"
#include "storage/storage.hpp"

#include <QDir>
#include <QStorageInfo>
#include <QVariantMap>
#include <algorithm>

namespace sailfish
{
bool MapsStorage::s_moveFailed = false;

MapsStorage::MapsStorage(Framework & framework, QObject * parent) : QObject(parent), m_framework(framework) {}

bool MapsStorage::HasPendingMove()
{
  return offline_storage::HasPendingMove();
}

QString MapsStorage::ApplyPendingMove(std::function<void(double)> const & progress)
{
  s_moveFailed = !offline_storage::ApplyPendingMove(progress);
  return offline_storage::ActivePath(offline_storage::Kind::Maps);
}

QVariantList MapsStorage::locations() const
{
  auto const current = currentFolder();
  QVariantList result;
  auto const add = [&](QString const & path, QString const & name, QString const & details)
  {
    result.append(QVariantMap{{"path", path}, {"name", name}, {"details", details}, {"current", path == current}});
  };
  auto const space = [](QStorageInfo const & volume)
  {
    return volume.isReady() ?
        Localized("maps_storage_free_size", {FormatSize(volume.bytesAvailable()), FormatSize(volume.bytesTotal())}) :
        QString();
  };

  add(offline_storage::InternalRoot(), Localized("maps_storage_internal"), space(QStorageInfo(QDir::homePath())));
  for (auto const & volume : QStorageInfo::mountedVolumes())
  {
    if (!volume.isValid() || !volume.isReady() || volume.isReadOnly() || !volume.rootPath().startsWith("/run/media/"))
      continue;
    auto const label = Localized("maps_storage_removable");
    auto const name = volume.name().isEmpty() ? label : label + " (" + volume.name() + ")";
    auto const path = offline_storage::Destination(volume.rootPath());
    if (!path.isEmpty())
      add(path, name, space(volume));
  }
  if (!current.isEmpty() && std::none_of(result.cbegin(), result.cend(), [](QVariant const & item)
      { return item.toMap().value("current").toBool(); }))
    add(current, current, offline_storage::IsAvailable(current) ? space(QStorageInfo(current)) :
                                                                  Localized("cmf_storage_unavailable"));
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
  return Localized("cmf_storage_separate");
}

QString MapsStorage::currentFolder() const
{
  return offline_storage::SelectedRoot();
}

bool MapsStorage::moveTo(QString const & path)
{
  for (auto const & location : locations())
  {
    auto const choice = location.toMap();
    if (choice.value("path").toString() == path)
      return choice.value("current").toBool() || Schedule(path);
  }
  return false;
}

bool MapsStorage::moveToFolder(QString const & folder)
{
  auto const path = offline_storage::Destination(folder);
  return !path.isEmpty() && (path == currentFolder() || Schedule(path));
}

bool MapsStorage::Schedule(QString const & path)
{
  if (m_movePending || !offline_storage::ScheduleMove(path))
    return false;
  m_movePending = true;
  emit changed();
  return true;
}
}  // namespace sailfish
