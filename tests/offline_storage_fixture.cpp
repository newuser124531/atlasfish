#include "sailfish/offline_storage.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <cassert>

using namespace sailfish::offline_storage;

namespace
{
void Write(QString const & path, QByteArray const & contents)
{
  assert(QDir().mkpath(QFileInfo(path).path()));
  QFile file(path);
  assert(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
  assert(file.write(contents) == contents.size());
}

QByteArray Read(QString const & path)
{
  QFile file(path);
  assert(file.open(QIODevice::ReadOnly));
  return file.readAll();
}

bool Apply()
{
  return ApplyPendingMoves([](double) {});
}
}

int main(int argc, char ** argv)
{
  QCoreApplication app(argc, argv);
  app.setApplicationName("atlasfish-test");
  auto const home = QDir::homePath();
  assert(QDir().mkpath(home + "/Downloads"));
  assert(QDir().mkpath(home + "/Documents"));
  auto const maps = DefaultPath(Kind::Maps);
  auto const voices = DefaultPath(Kind::Voices);
  auto const transit = DefaultPath(Kind::Transit);
  Write(maps + "/260101/Andorra.mwm", "offline map");
  Write(maps + "/backups/journey.gpx", "a backup");
  Write(voices + "/english/installed.json", "voice receipt");
  Write(transit + "/Transport/timetable.json", "timetable");
  Write(transit + "/Networks/network.json", "network");
  Write(transit + "/notes.txt", "personal notes");

  auto const targetMaps = Destination(Kind::Maps, home + "/Downloads");
  assert(targetMaps == home + "/Downloads/atlasfish-maps");
  assert(ScheduleMove(Kind::Maps, targetMaps) && HasPendingMove());
  assert(Apply() && !HasPendingMove());
  assert(ActivePath(Kind::Maps) == targetMaps);
  assert(Read(targetMaps + "/260101/Andorra.mwm") == "offline map");
  assert(!QFileInfo::exists(maps + "/260101/Andorra.mwm"));
  assert(Read(voices + "/english/installed.json") == "voice receipt");
  assert(Read(maps + "/backups/journey.gpx") == "a backup");
  assert(!QFileInfo::exists(targetMaps + "/voice-packs"));

  auto const targetVoices = Destination(Kind::Voices, home + "/Documents");
  assert(ScheduleMove(Kind::Voices, targetVoices) && Apply());
  assert(ActivePath(Kind::Voices) == targetVoices);
  assert(Read(targetVoices + "/english/installed.json") == "voice receipt");
  assert(!QFileInfo::exists(voices + "/english/installed.json"));

  auto const targetTransit = Destination(Kind::Transit, home + "/Downloads");
  Write(targetTransit + "/Networks/network.json", "network");
  Write(targetTransit + "/Transport/timetable.json", "keep this version");
  assert(ScheduleMove(Kind::Transit, targetTransit));
  assert(!Apply() && !HasPendingMove());
  assert(ActivePath(Kind::Transit) == transit);
  assert(Read(targetTransit + "/Transport/timetable.json") == "keep this version");
  assert(Read(transit + "/Transport/timetable.json") == "timetable");
  assert(QFile::remove(targetTransit + "/Transport/timetable.json"));
  assert(ScheduleMove(Kind::Transit, targetTransit) && Apply());
  assert(Read(targetTransit + "/Networks/network.json") == "network");
  assert(Read(targetTransit + "/Transport/timetable.json") == "timetable");
  assert(Read(transit + "/notes.txt") == "personal notes");
  assert(!QFileInfo::exists(targetTransit + "/notes.txt"));

  assert(!ScheduleMove(Kind::Voices, targetMaps + "/nested"));
  assert(!EnsureDirectory("/run/media/atlasfish-no-card-test/atlasfish-voices"));
  assert(QDir().rename(targetVoices, targetVoices + "-away"));
  assert(ActivePath(Kind::Voices) == voices);
  assert(QDir().rename(targetVoices + "-away", targetVoices));
  assert(ActivePath(Kind::Voices) == targetVoices);
  assert(ScheduleMove(Kind::Maps, maps) && Apply());
  assert(Read(maps + "/260101/Andorra.mwm") == "offline map");

  // Older versions could put voice-packs inside the selected maps folder.
  auto const settingsPath = QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))
                                .filePath("maps_storage.conf");
  QSettings settings(settingsPath, QSettings::IniFormat);
  settings.setValue("mapsStorage", targetMaps);
  settings.remove("voicesStorage");
  settings.sync();
  assert(QDir(voices).removeRecursively());
  auto const legacy = targetMaps + "/voice-packs";
  Write(legacy + "/legacy-english/installed.json", "legacy voice");
  assert(ActivePath(Kind::Voices) == legacy);
  assert(ScheduleMove(Kind::Maps, maps) && Apply());
  assert(ActivePath(Kind::Voices) == legacy);
  assert(Read(legacy + "/legacy-english/installed.json") == "legacy voice");
}
