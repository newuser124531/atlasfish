#include "sailfish/offline_storage.hpp"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QUrl>

#include <array>
#include <vector>

namespace sailfish
{
namespace offline_storage
{
namespace
{
std::array<Kind, 3> constexpr kKinds{{Kind::Maps, Kind::Voices, Kind::Transit}};

struct Keys
{
  char const * current;
  char const * pending;
  char const * folder;
};

Keys StorageKeys(Kind kind)
{
  switch (kind)
  {
  case Kind::Maps: return {"mapsStorage", "pendingMove", "atlasfish-maps"};
  case Kind::Voices: return {"voicesStorage", "pendingVoices", "atlasfish-voices"};
  case Kind::Transit: return {"transitStorage", "pendingTransit", "atlasfish-transit"};
  }
  return {"", "", ""};
}

QString SettingsFile()
{
  return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/maps_storage.conf";
}

bool Contains(QString const & parent, QString const & path)
{
  return path == parent || path.startsWith(parent + '/');
}

bool IsMounted(QString const & path)
{
  if (!Contains(QStringLiteral("/run/media"), path))
    return true;
  // When a card is out, QStorageInfo(path) can fall back to the phone filesystem.
  for (auto const & volume : QStorageInfo::mountedVolumes())
  {
    if (volume.isValid() && volume.isReady() && !volume.isReadOnly() &&
        volume.rootPath().startsWith("/run/media/") && Contains(volume.rootPath(), path))
      return true;
  }
  return false;
}

bool Ready(QString const & path)
{
  QFileInfo const info(path);
  return !path.isEmpty() && IsMounted(path) && info.isDir() && info.isWritable() &&
         info.canonicalFilePath() == path;
}

bool Included(Kind kind, QString const & relative)
{
  auto const first = relative.section('/', 0, 0);
  if (kind == Kind::Maps)
    return first != "voice-packs" && first != "backups";
  if (kind == Kind::Voices)
    return !first.startsWith('.');
  return first == "Networks" || first == "Transport";
}

struct File
{
  QString from;
  QString to;
  qint64 size;
  bool exists;
};

bool SameFile(QString const & from, QString const & to)
{
  QFile left(from), right(to);
  if (!left.open(QIODevice::ReadOnly) || !right.open(QIODevice::ReadOnly) || left.size() != right.size())
    return false;
  while (!left.atEnd())
  {
    auto const bytes = left.read(256 * 1024);
    if (bytes.isEmpty() || bytes != right.read(bytes.size()))
      return false;
  }
  return true;
}

bool Plan(Kind kind, QString const & from, QString const & to, std::vector<File> & files)
{
  if (from == to || Contains(from, to) || Contains(to, from))
    return false;
  if (!QFileInfo::exists(from))
    return !QFileInfo(from).isSymLink();
  if (!Ready(from))
    return false;

  auto const filters = QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System;
  for (QDirIterator it(from, filters, QDirIterator::Subdirectories); it.hasNext();)
  {
    auto const source = it.next();
    auto const relative = QDir(from).relativeFilePath(source);
    if (!Included(kind, relative))
      continue;

    auto const target = QDir(to).filePath(relative);
    auto const dest = QFileInfo(target);
    auto const entry = it.fileInfo();
    if (entry.isSymLink() || dest.isSymLink())
      return false;
    if (entry.isDir())
    {
      if (dest.exists() && (!dest.isDir() || dest.canonicalFilePath() != target))
        return false;
      continue;
    }
    if (!entry.isFile() ||
        (dest.exists() && (!dest.isFile() || dest.canonicalFilePath() != target || !SameFile(source, target))))
      return false;
    files.push_back({source, target, entry.size(), dest.exists()});
  }
  return true;
}

bool Copy(File const & file)
{
  if (!EnsureDirectory(QFileInfo(file.to).path()) || QFileInfo::exists(file.to) || QFileInfo(file.to).isSymLink())
    return false;
  QFile source(file.from);
  QSaveFile target(file.to);
  target.setDirectWriteFallback(false);
  if (!source.open(QIODevice::ReadOnly) || !target.open(QIODevice::WriteOnly))
    return false;
  qint64 copied = 0;
  while (!source.atEnd())
  {
    auto const bytes = source.read(256 * 1024);
    if (bytes.isEmpty() || target.write(bytes) != bytes.size())
      return false;
    copied += bytes.size();
  }
  return copied == file.size && target.commit();
}

bool Move(Kind kind, QSettings & settings, QString const & to, std::function<void(double)> const & progress)
{
  auto const keys = StorageKeys(kind);
  auto const from = ActivePath(kind);
  if (from == to)
    return true;

  std::vector<File> files;
  if (!EnsureDirectory(to) || !Plan(kind, from, to, files))
    return false;

  qint64 done = 0, total = 0;
  for (auto const & file : files)
    total += file.size;
  std::vector<QString> created;
  auto const rollback = [&] {
    if (Ready(to))
      for (auto const & file : created)
        QFile::remove(file);
  };
  for (auto const & file : files)
  {
    if (!file.exists)
    {
      if (!Copy(file))
      {
        rollback();
        return false;
      }
      created.push_back(file.to);
    }
    done += file.size;
    progress(total > 0 ? static_cast<double>(done) / total : 1.);
  }

  if (!Ready(to))
    return false;
  auto const previous = settings.value(keys.current);
  auto const voiceKeys = StorageKeys(Kind::Voices);
  auto const legacyVoices = QDir(from).filePath("voice-packs");
  bool const keepLegacyVoices = kind == Kind::Maps && from != DefaultPath(Kind::Maps) &&
                                ActivePath(Kind::Voices) == legacyVoices &&
                                settings.value(voiceKeys.current).toString().isEmpty();
  if (keepLegacyVoices)
    settings.setValue(voiceKeys.current, legacyVoices);
  settings.setValue(keys.current, to == DefaultPath(kind) ? QString() : to);
  settings.sync();
  if (settings.status() != QSettings::NoError)
  {
    settings.setValue(keys.current, previous);
    if (keepLegacyVoices)
      settings.remove(voiceKeys.current);
    rollback();
    return false;
  }

  // The previous files stay intact until the destination is committed. A retry can reuse identical copies.
  for (auto const & file : files)
  {
    auto const source = QFileInfo(file.from);
    auto const target = QFileInfo(file.to);
    if (Ready(to) && Ready(from) && source.canonicalFilePath() == file.from &&
        target.canonicalFilePath() == file.to && target.size() == file.size &&
        (!file.exists || SameFile(file.from, file.to)))
      QFile::remove(file.from);
  }
  return true;
}
}  // namespace

QString DefaultPath(Kind kind)
{
  auto const data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  switch (kind)
  {
  case Kind::Maps: return data;
  case Kind::Voices: return QDir(data).filePath("voice-packs");
  case Kind::Transit:
    return QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath("AtlasFish");
  }
  return {};
}

QString ActivePath(Kind kind)
{
  auto const configured = QSettings(SettingsFile(), QSettings::IniFormat).value(StorageKeys(kind).current).toString();
  if (Ready(configured))
    return configured;
  auto const fallback = DefaultPath(kind);
  if (kind == Kind::Voices && configured.isEmpty() && !QFileInfo::exists(fallback))
  {
    // Older versions also moved the voice-packs subfolder when moving maps to a card.
    auto const legacy = QDir(ActivePath(Kind::Maps)).filePath("voice-packs");
    if (Ready(legacy))
      return legacy;
  }
  return fallback;
}

QString Destination(Kind kind, QString const & parent)
{
  auto const path = parent.startsWith("file:") ? QUrl(parent).toLocalFile() : parent;
  if (path.isEmpty() || !QDir::isAbsolutePath(path))
    return {};
  auto const canonical = QFileInfo(path).canonicalFilePath();
  auto const home = QFileInfo(QDir::homePath()).canonicalFilePath();
  if (!Ready(canonical) || (!Contains(home, canonical) && !Contains("/run/media", canonical)))
    return {};
  return QDir(canonical).filePath(StorageKeys(kind).folder);
}

bool EnsureDirectory(QString const & path)
{
  if (path.isEmpty() || !QDir::isAbsolutePath(path) || !IsMounted(path))
    return false;
  QFileInfo existing(path);
  while (!existing.exists() && !existing.isSymLink())
    existing = QFileInfo(existing.absolutePath());
  if (!existing.isDir() || existing.canonicalFilePath() != existing.absoluteFilePath())
    return false;
  return QDir().mkpath(path) && Ready(path);
}

bool HasPendingMove()
{
  QSettings const settings(SettingsFile(), QSettings::IniFormat);
  for (auto kind : kKinds)
    if (!settings.value(StorageKeys(kind).pending).toString().isEmpty())
      return true;
  return false;
}

bool ScheduleMove(Kind kind, QString const & path)
{
  if (path.isEmpty() || !QDir::isAbsolutePath(path) || QDir::cleanPath(path) != path)
    return false;
  auto const from = ActivePath(kind);
  if (path == from)
    return true;
  if (Contains(path, from) || Contains(from, path))
    return false;
  for (auto other : kKinds)
  {
    if (other == kind)
      continue;
    auto const used = ActivePath(other);
    // The existing phone default nests voice-packs inside the map root, which excludes them explicitly.
    if (other == Kind::Maps && kind == Kind::Voices && path == DefaultPath(kind) && used == DefaultPath(other))
      continue;
    if (other == Kind::Voices && kind == Kind::Maps && used == DefaultPath(other) && path == DefaultPath(kind))
      continue;
    if (Contains(used, path) || Contains(path, used))
      return false;
  }
  if (!EnsureDirectory(path))
    return false;
  QSettings settings(SettingsFile(), QSettings::IniFormat);
  settings.setValue(StorageKeys(kind).pending, path);
  settings.sync();
  return settings.status() == QSettings::NoError;
}

bool ApplyPendingMoves(std::function<void(double)> const & progress)
{
  QSettings settings(SettingsFile(), QSettings::IniFormat);
  bool success = true;
  for (auto kind : kKinds)
  {
    auto const keys = StorageKeys(kind);
    auto const target = settings.value(keys.pending).toString();
    if (target.isEmpty())
      continue;
    success = Move(kind, settings, target, progress) && success;
    settings.remove(keys.pending);
    settings.sync();
  }
  return success && settings.status() == QSettings::NoError;
}
}
}
