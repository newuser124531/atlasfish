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
  return ApplyPendingMove([](double) {});
}
}

int main(int argc, char ** argv)
{
  QCoreApplication app(argc, argv);
  app.setApplicationName("atlasfish-test");
  auto const home = QDir::homePath();
  assert(QDir().mkpath(home + "/Downloads"));
  assert(QDir().mkpath(home + "/Documents"));
  auto const phone = InternalRoot();
  assert(SelectedRoot() == phone);
  assert(ActivePath(Kind::Maps) == phone);
  assert(ActivePath(Kind::Voices) == phone + "/voice-packs");
  assert(ActivePath(Kind::Transit) == phone + "/offline-transit");

  auto const configPath = QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))
                              .filePath("maps_storage.conf");
  auto const oldMaps = home + "/maps";
  auto const oldVoices = home + "/voices";
  auto const oldTransit = home + "/Documents/AtlasFish";
  Write(oldMaps + "/260101/Andorra.mwm", "offline map");
  Write(oldMaps + "/settings.ini", "routing preferences");
  Write(oldMaps + "/backups/journey.gpx", "a backup");
  Write(oldVoices + "/english/installed.json", "voice receipt");
  Write(oldTransit + "/Transport/timetable.json", "timetable");
  Write(oldTransit + "/Networks/network.json", "network");
  Write(oldTransit + "/notes.txt", "personal notes");
  {
    QSettings settings(configPath, QSettings::IniFormat);
    settings.setValue("mapsStorage", oldMaps);
    settings.setValue("voicesStorage", oldVoices);
    settings.sync();
  }
  assert(SelectedRoot().isEmpty());
  assert(ActivePath(Kind::Transit) == oldTransit);

  auto const target = Destination(home + "/Downloads");
  assert(target == home + "/Downloads/atlasfish-downloads");
  Write(target + "/offline-transit/Networks/network.json", "network");
  Write(target + "/offline-transit/Transport/timetable.json", "keep this version");
  Write(home + "/Downloads/notes.txt", "unrelated file");
  assert(!ScheduleMove(oldMaps + "/nested"));
  assert(ScheduleMove(target));
  assert(!Apply() && !HasPendingMove());
  assert(ActivePath(Kind::Maps) == oldMaps && ActivePath(Kind::Voices) == oldVoices);
  assert(ActivePath(Kind::Transit) == oldTransit);
  assert(Read(oldMaps + "/260101/Andorra.mwm") == "offline map");
  assert(Read(oldVoices + "/english/installed.json") == "voice receipt");
  assert(Read(target + "/offline-transit/Transport/timetable.json") == "keep this version");
  assert(!QFileInfo::exists(target + "/260101/Andorra.mwm"));
  assert(QFile::remove(target + "/offline-transit/Transport/timetable.json"));

  assert(ScheduleMove(target) && HasPendingMove());
  double progress = 0;
  assert(ApplyPendingMove([&](double value) { assert(value >= progress && value <= 1.); progress = value; }));
  assert(progress == 1. && !HasPendingMove());
  assert(SelectedRoot() == target && ActivePath(Kind::Maps) == target);
  assert(Destination(target) == target);
  assert(ActivePath(Kind::Voices) == target + "/voice-packs");
  assert(ActivePath(Kind::Transit) == target + "/offline-transit");
  assert(Read(target + "/260101/Andorra.mwm") == "offline map");
  assert(Read(target + "/settings.ini") == "routing preferences");
  assert(Read(target + "/voice-packs/english/installed.json") == "voice receipt");
  assert(Read(target + "/offline-transit/Networks/network.json") == "network");
  assert(Read(target + "/offline-transit/Transport/timetable.json") == "timetable");
  assert(!QFileInfo::exists(oldMaps + "/260101/Andorra.mwm"));
  assert(!QFileInfo::exists(oldVoices + "/english/installed.json"));
  assert(!QFileInfo::exists(oldTransit + "/Transport/timetable.json"));
  assert(Read(oldMaps + "/backups/journey.gpx") == "a backup");
  assert(Read(oldTransit + "/notes.txt") == "personal notes");
  assert(Read(home + "/Downloads/notes.txt") == "unrelated file");

  auto const interrupted = Destination(home + "/Documents");
  assert(ScheduleMove(interrupted));
  bool conflictAdded = false;
  assert(!ApplyPendingMove([&](double) {
    if (conflictAdded)
      return;
    conflictAdded = true;
    Write(interrupted + "/voice-packs/english/installed.json", "conflicting receipt");
  }));
  assert(conflictAdded && SelectedRoot() == target && !HasPendingMove());
  assert(!QFileInfo::exists(interrupted + "/260101/Andorra.mwm"));
  assert(Read(interrupted + "/voice-packs/english/installed.json") == "conflicting receipt");
  assert(Read(target + "/260101/Andorra.mwm") == "offline map");

  assert(!ScheduleMove(target + "/nested"));
  assert(!EnsureDirectory("/run/media/atlasfish-no-card-test/atlasfish-voices"));
  assert(!ScheduleMove("/run/media/atlasfish-no-card-test/atlasfish-downloads"));
  assert(QDir().rename(target, target + "-away"));
  assert(!IsAvailable(target) && SelectedRoot() == target);
  assert(ActivePath(Kind::Maps) == phone && !ScheduleMove(phone));
  assert(QDir().rename(target + "-away", target));
  assert(IsAvailable(target) && ActivePath(Kind::Voices) == target + "/voice-packs");

  assert(QDir().mkpath(phone));
  assert(QFile::link(oldVoices, phone + "/voice-packs"));
  assert(ScheduleMove(phone) && !Apply());
  assert(SelectedRoot() == target && Read(target + "/260101/Andorra.mwm") == "offline map");
  assert(!QFileInfo::exists(phone + "/260101/Andorra.mwm"));
  assert(QFile::remove(phone + "/voice-packs"));
  assert(ScheduleMove(phone) && Apply());
  assert(SelectedRoot() == phone);
  assert(Read(phone + "/260101/Andorra.mwm") == "offline map");
  assert(Read(phone + "/voice-packs/english/installed.json") == "voice receipt");
  assert(Read(phone + "/offline-transit/Transport/timetable.json") == "timetable");

  // An upgrade can arrive before an old, map-only move has run.
  {
    QSettings settings(configPath, QSettings::IniFormat);
    settings.clear();
    settings.setValue("pendingMove", oldMaps);
    settings.sync();
  }
  assert(HasPendingMove() && Apply() && !HasPendingMove());
  assert(ActivePath(Kind::Maps) == oldMaps);
  assert(ActivePath(Kind::Voices) == phone + "/voice-packs");
  assert(Read(oldMaps + "/260101/Andorra.mwm") == "offline map");
  assert(ScheduleMove(phone) && Apply());
  assert(SelectedRoot() == phone);
  assert(Read(phone + "/voice-packs/english/installed.json") == "voice receipt");

  // Older cards may have voices nested in the maps folder, before separate paths existed.
  assert(QDir(phone + "/voice-packs").removeRecursively());
  Write(oldMaps + "/260101/Lisbon.mwm", "another map");
  Write(oldMaps + "/voice-packs/legacy/installed.json", "legacy voice");
  {
    QSettings settings(configPath, QSettings::IniFormat);
    settings.clear();
    settings.setValue("mapsStorage", oldMaps);
    settings.sync();
  }
  assert(ActivePath(Kind::Voices) == oldMaps + "/voice-packs");
  assert(ScheduleMove(target) && Apply());
  assert(Read(target + "/260101/Lisbon.mwm") == "another map");
  assert(Read(target + "/voice-packs/legacy/installed.json") == "legacy voice");
}
