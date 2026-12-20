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

#include <algorithm>
#include <array>
#include <vector>

namespace sailfish
{
namespace offline_storage
{
namespace
{
std::array<Kind, 3> constexpr kKinds{{Kind::Maps, Kind::Voices, Kind::Transit}};
using Locations = std::array<QString, kKinds.size()>;
char const kRoot[] = "offlineStorage";
char const kPendingRoot[] = "pendingOfflineStorage";
char const kFolder[] = "atlasfish-downloads";
char const kVoices[] = "voice-packs";
char const kTransit[] = "offline-transit";

struct LegacyKeys
{
  char const * current;
  char const * pending;
};

std::array<LegacyKeys, kKinds.size()> constexpr kLegacyKeys{{
    {"mapsStorage", "pendingMove"}, {"voicesStorage", "pendingVoices"}, {"transitStorage", "pendingTransit"}}};

size_t Index(Kind kind) { return static_cast<size_t>(kind); }

QString SettingsFile()
{
  return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/maps_storage.conf";
}

bool Contains(QString const & parent, QString const & path)
{
  return path == parent || path.startsWith(parent + '/');
}

bool Overlaps(QString const & first, QString const & second)
{
  return Contains(first, second) || Contains(second, first);
}

Locations Under(QString const & root)
{
  return {root, QDir(root).filePath(kVoices), QDir(root).filePath(kTransit)};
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
  return !path.isEmpty() && IsMounted(path) && info.isDir() && info.isReadable() && info.isWritable() &&
         info.canonicalFilePath() == path;
}

bool HasTransitFiles(QString const & path)
{
  for (auto const & subfolder : {"Networks", "Transport"})
  {
    QDirIterator it(QDir(path).filePath(subfolder), QDir::Files, QDirIterator::Subdirectories);
    if (it.hasNext())
      return true;
  }
  return false;
}

Locations ConfiguredPaths(QSettings const & settings)
{
  auto const root = settings.value(kRoot).toString();
  if (!root.isEmpty())
    return Under(root);

  auto paths = Under(InternalRoot());
  for (auto kind : kKinds)
  {
    auto const index = Index(kind);
    auto const saved = settings.value(kLegacyKeys[index].current).toString();
    if (!saved.isEmpty())
      paths[index] = saved;
  }
  auto const voice = Index(Kind::Voices);
  auto const legacyVoice = Under(paths[Index(Kind::Maps)])[voice];
  if (settings.value(kLegacyKeys[voice].current).toString().isEmpty() &&
      !QFileInfo::exists(paths[voice]) && Ready(legacyVoice))
    paths[voice] = legacyVoice;

  auto const transit = Index(Kind::Transit);
  auto const documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
  auto const legacyTransit = QDir(documents).filePath("AtlasFish");
  if (settings.value(kLegacyKeys[transit].current).toString().isEmpty() &&
      !HasTransitFiles(paths[transit]) && HasTransitFiles(legacyTransit))
    paths[transit] = legacyTransit;
  return paths;
}

bool Included(Kind kind, QString const & relative)
{
  auto const first = relative.section('/', 0, 0);
  if (kind == Kind::Maps)
    return first != kVoices && first != kTransit && first != "backups";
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
  auto const expected = left.size();
  while (!left.atEnd())
  {
    auto const bytes = left.read(256 * 1024);
    if (bytes.isEmpty() || bytes != right.read(bytes.size()))
      return false;
  }
  return left.pos() == expected && right.pos() == expected && left.atEnd() && right.atEnd() &&
         left.error() == QFileDevice::NoError && right.error() == QFileDevice::NoError;
}

bool Plan(Kind kind, QString const & from, QString const & to, std::vector<File> & files)
{
  if (!IsMounted(from))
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
    if (entry.isSymLink() || !entry.isReadable() || dest.isSymLink())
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

bool Copy(File const & file, std::function<void(qint64)> const & copiedBytes)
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
    copiedBytes(bytes.size());
  }
  return copied == file.size && !QFileInfo::exists(file.to) && !QFileInfo(file.to).isSymLink() && target.commit();
}

bool ReservedChild(Kind parent, QString const & root, Kind child, QString const & path)
{
  return parent == Kind::Maps && child != Kind::Maps && path == Under(root)[Index(child)];
}

bool ShareMapRoot(Kind first, QString const & left, Kind second, QString const & right)
{
  return ReservedChild(first, left, second, right) || ReservedChild(second, right, first, left);
}

bool SafeTargets(Locations const & from, Locations const & to)
{
  for (auto kind : kKinds)
  {
    auto const i = Index(kind);
    if (from[i] == to[i])
      continue;
    for (auto other : kKinds)
    {
      auto const j = Index(other);
      if (Overlaps(from[j], to[i]) && !(from[j] == to[j] && ShareMapRoot(other, from[j], kind, to[i])))
        return false;
      if (i != j && Overlaps(to[j], to[i]) && !ShareMapRoot(other, to[j], kind, to[i]))
        return false;
    }
  }
  return true;
}

void ClearPending(QSettings & settings)
{
  settings.remove(kPendingRoot);
  for (auto const & keys : kLegacyKeys)
    settings.remove(keys.pending);
}

bool SourceStoragePresent(QSettings const & settings, Locations const & paths)
{
  auto const root = settings.value(kRoot).toString();
  if (!root.isEmpty())
    return Ready(root);
  for (auto kind : kKinds)
  {
    auto const i = Index(kind);
    if (!IsMounted(paths[i]) || (!settings.value(kLegacyKeys[i].current).toString().isEmpty() && !Ready(paths[i])))
      return false;
  }
  return true;
}

bool SaveLocations(QSettings & settings, QString const & root, Locations const & paths)
{
  auto const previous = settings.value(kRoot);
  std::array<QVariant, kKinds.size()> legacy;
  for (auto kind : kKinds)
  {
    auto const i = Index(kind);
    legacy[i] = settings.value(kLegacyKeys[i].current);
    if (root.isEmpty() && Ready(paths[i]))
      settings.setValue(kLegacyKeys[i].current, paths[i]);
    else
      settings.remove(kLegacyKeys[i].current);
  }
  settings.setValue(kRoot, root);
  ClearPending(settings);
  settings.sync();
  if (settings.status() == QSettings::NoError)
    return true;

  // Restore the old values in memory too if the settings could not be committed.
  settings.setValue(kRoot, previous);
  for (auto kind : kKinds)
    settings.setValue(kLegacyKeys[Index(kind)].current, legacy[Index(kind)]);
  return false;
}

bool Move(QSettings & settings, QString const & root, Locations const & from, Locations const & to,
          std::function<void(double)> const & progress)
{
  if (!SourceStoragePresent(settings, from) || !SafeTargets(from, to))
    return false;

  std::vector<File> files;
  for (auto kind : kKinds)
  {
    auto const i = Index(kind);
    if (from[i] != to[i] && (!EnsureDirectory(to[i]) || !Plan(kind, from[i], to[i], files)))
      return false;
  }
  qint64 total = 0, done = 0;
  for (auto const & file : files)
    if (!file.exists)
      total += file.size;
  if (!root.isEmpty())
  {
    auto const available = QStorageInfo(root).bytesAvailable();
    if (available >= 0 && total > available)
      return false;
  }

  std::vector<QString> created;
  auto const copiedBytes = [&](qint64 bytes)
  {
    done += bytes;
    progress(total > 0 ? static_cast<double>(done) / total : 1.);
  };
  bool const copied = std::all_of(files.cbegin(), files.cend(), [&](File const & file)
  {
    if (!file.exists)
    {
      if (!Copy(file, copiedBytes))
        return false;
      created.push_back(file.to);
    }
    return IsMounted(file.to) && SameFile(file.from, file.to);
  });
  bool const available = root.isEmpty() || Ready(root);
  if (!copied || !available || !SaveLocations(settings, root, to))
  {
    for (auto const & path : created)
      if (IsMounted(path) && QFileInfo(path).canonicalFilePath() == path)
        QFile::remove(path);
    return false;
  }

  // Keep the original libraries until the files are verified and the new setting is committed.
  for (auto const & file : files)
    if (IsMounted(file.from) && IsMounted(file.to) && QFileInfo(file.from).canonicalFilePath() == file.from &&
        QFileInfo(file.to).canonicalFilePath() == file.to && SameFile(file.from, file.to))
      QFile::remove(file.from);
  progress(1.);
  return true;
}
}  // namespace

QString InternalRoot()
{
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

QString SelectedRoot()
{
  QSettings const settings(SettingsFile(), QSettings::IniFormat);
  auto const root = settings.value(kRoot).toString();
  if (!root.isEmpty())
    return root;
  return ConfiguredPaths(settings) == Under(InternalRoot()) ? InternalRoot() : QString();
}

QString ActivePath(Kind kind)
{
  QSettings const settings(SettingsFile(), QSettings::IniFormat);
  auto const root = settings.value(kRoot).toString();
  auto const fallback = Under(InternalRoot())[Index(kind)];
  if (!root.isEmpty() && !Ready(root))
    return fallback;
  auto const configured = ConfiguredPaths(settings)[Index(kind)];
  auto const info = QFileInfo(configured);
  if (Ready(configured) || (!root.isEmpty() && !info.exists() && !info.isSymLink()))
    return configured;
  return fallback;
}

QString Destination(QString const & parent)
{
  auto const path = parent.startsWith("file:") ? QUrl(parent).toLocalFile() : parent;
  if (path.isEmpty() || !QDir::isAbsolutePath(path))
    return {};
  auto const canonical = QFileInfo(path).canonicalFilePath();
  auto const home = QFileInfo(QDir::homePath()).canonicalFilePath();
  if (!Ready(canonical) || (!Contains(home, canonical) && !Contains("/run/media", canonical)))
    return {};
  return canonical == SelectedRoot() || QFileInfo(canonical).fileName() == kFolder
         ? canonical : QDir(canonical).filePath(kFolder);
}

bool IsAvailable(QString const & root) { return Ready(root); }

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
  return !settings.value(kPendingRoot).toString().isEmpty() ||
         std::any_of(kLegacyKeys.cbegin(), kLegacyKeys.cend(), [&](LegacyKeys const & keys)
         { return !settings.value(keys.pending).toString().isEmpty(); });
}

bool ScheduleMove(QString const & root)
{
  if (root.isEmpty() || !QDir::isAbsolutePath(root) || QDir::cleanPath(root) != root)
    return false;
  QSettings settings(SettingsFile(), QSettings::IniFormat);
  auto const from = ConfiguredPaths(settings);
  if (!SourceStoragePresent(settings, from) || !SafeTargets(from, Under(root)) ||
      !EnsureDirectory(root))
    return false;
  settings.setValue(kPendingRoot, root);
  settings.sync();
  return settings.status() == QSettings::NoError;
}

bool ApplyPendingMove(std::function<void(double)> const & progress)
{
  QSettings settings(SettingsFile(), QSettings::IniFormat);
  auto const root = settings.value(kPendingRoot).toString();
  auto const from = ConfiguredPaths(settings);
  auto to = root.isEmpty() ? from : Under(root);
  if (root.isEmpty())
  {
    for (auto kind : kKinds)
    {
      auto const i = Index(kind);
      auto const target = settings.value(kLegacyKeys[i].pending).toString();
      if (!target.isEmpty())
        to[i] = target;
    }
    if (from == to)
    {
      ClearPending(settings);
      settings.sync();
      return settings.status() == QSettings::NoError;
    }
  }
  if (Move(settings, root, from, to, progress))
    return true;
  ClearPending(settings);
  settings.sync();
  return false;
}
}
}
