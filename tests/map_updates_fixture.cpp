#include <cassert>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <utility>

#define emit

@PRODUCTION_CONSTANTS@

struct QDateTime
{
  static inline int64_t now = 200000;
  static int64_t currentMSecsSinceEpoch() { return now * 1000; }
};

struct AppSettings
{
  static inline bool wifi = true;
  static bool IsOnWifi() { return wifi; }
};

namespace settings
{
int64_t lastCheck = 0;
void Set(std::string_view key, int64_t seconds)
{
  assert(key == kLastAutomaticMapCheck);
  lastCheck = seconds;
}
}

template <typename T>
T LoadSetting(std::string_view key, T fallback)
{
  assert(key == kLastAutomaticMapCheck);
  return settings::lastCheck == 0 ? fallback : settings::lastCheck;
}

namespace storage
{
enum class CheckUpdatesStatus { Updated, NoUpdate, EOL, Error };
struct Storage
{
  bool busy = false;
  bool enoughSpace = true;
  int checks = 0;
  bool IsDownloadInProgress() const { return busy; }
  int GetRootId() const { return 1; }
  void RunCountriesCheckAsyncSaveOnly() { ++checks; }
};

bool IsEnoughSpaceForUpdate(int id, Storage const & storage)
{
  assert(id == storage.GetRootId());
  return storage.enoughSpace;
}
}

std::string_view Localized(std::string_view key) { return key; }

struct DownloadStatus
{
  storage::Storage m_storage;
  bool m_checkingUpdates = false;
  bool m_automaticCheck = false;
  bool m_automaticUpdateReady = false;
  bool hasMaps = true;
  int outdated = 0;
  int updateRequests = 0;
  int mapChanges = 0;
  std::string_view lastMessage;

  bool noMaps() const { return !hasMaps; }
  int updateCount() const { return outdated; }
  void updateAll() { ++updateRequests; }
  void checkingUpdatesChanged() {}
  void mapsChanged() { ++mapChanges; }
  void updatesChecked(std::string_view message) { lastMessage = message; }
  void checkUpdates();
  void runAutomaticMapUpdates();
  void OnUpdatesChecked(storage::CheckUpdatesStatus status);
};

@PRODUCTION_METHODS@

int main()
{
  using Status = storage::CheckUpdatesStatus;
  DownloadStatus downloads;
  downloads.hasMaps = false;
  downloads.runAutomaticMapUpdates();
  downloads.hasMaps = true;
  downloads.m_storage.busy = true;
  downloads.runAutomaticMapUpdates();
  downloads.m_storage.busy = false;
  AppSettings::wifi = false;
  downloads.runAutomaticMapUpdates();
  assert(downloads.m_storage.checks == 0 && settings::lastCheck == 0);

  AppSettings::wifi = true;
  downloads.runAutomaticMapUpdates();
  downloads.runAutomaticMapUpdates();
  assert(downloads.m_storage.checks == 1 && downloads.m_checkingUpdates);
  downloads.outdated = 2;
  downloads.OnUpdatesChecked(Status::Updated);
  assert(downloads.mapChanges == 1 && downloads.lastMessage.empty());

  // A connection change after the catalogue fetch must defer the map download.
  AppSettings::wifi = false;
  downloads.runAutomaticMapUpdates();
  assert(downloads.updateRequests == 0 && downloads.m_automaticUpdateReady);
  AppSettings::wifi = true;
  downloads.runAutomaticMapUpdates();
  downloads.runAutomaticMapUpdates();
  assert(downloads.updateRequests == 1 && downloads.m_storage.checks == 1);
  assert(settings::lastCheck == QDateTime::now);

  // The manual check still runs during the automatic interval and reports its result.
  downloads.checkUpdates();
  downloads.OnUpdatesChecked(Status::NoUpdate);
  assert(downloads.m_storage.checks == 2);
  assert(downloads.lastMessage == "downloader_check_updates_updated");

  downloads.outdated = 0;
  downloads.checkUpdates();
  downloads.OnUpdatesChecked(Status::NoUpdate);
  assert(downloads.lastMessage == "downloader_check_updates_no_updates");
  downloads.outdated = 2;

  QDateTime::now += kAutomaticMapCheckInterval;
  downloads.runAutomaticMapUpdates();
  downloads.OnUpdatesChecked(Status::NoUpdate);
  downloads.m_storage.enoughSpace = false;
  downloads.runAutomaticMapUpdates();
  assert(downloads.updateRequests == 1 && settings::lastCheck == QDateTime::now);

  QDateTime::now += kAutomaticMapCheckInterval;
  downloads.runAutomaticMapUpdates();
  downloads.OnUpdatesChecked(Status::EOL);
  downloads.m_storage.enoughSpace = true;
  downloads.runAutomaticMapUpdates();
  assert(downloads.m_storage.checks == 5 && downloads.updateRequests == 2);
  assert(!downloads.m_automaticUpdateReady && settings::lastCheck == QDateTime::now);

  QDateTime::now += kAutomaticMapCheckInterval;
  downloads.runAutomaticMapUpdates();
  downloads.OnUpdatesChecked(Status::Error);
  downloads.runAutomaticMapUpdates();
  assert(downloads.m_storage.checks == 6 && downloads.updateRequests == 2);
  assert(!downloads.m_automaticUpdateReady && settings::lastCheck == QDateTime::now);
  std::cout << "Automatic map update cadence, connectivity, free space and manual checks: PASS\n";
}
