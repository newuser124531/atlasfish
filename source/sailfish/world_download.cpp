// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include "sailfish/world_download.hpp"
#include <QTimer>

#include "sailfish/helpers.hpp"

#include "map/framework.hpp"
#include "map/search_api.hpp"

#include "storage/downloader.hpp"
#include "storage/map_files_downloader.hpp"
#include "storage/storage.hpp"

#include "platform/http_request.hpp"
#include "platform/platform.hpp"

#include "geometry/mercator.hpp"

#include "base/logging.hpp"

#include <QPointer>

#include <memory>

namespace sailfish
{
namespace
{
// A downloader of its own, as on Android: the one of Storage queues whole countries only. Static: its server list
// request runs on the network thread and may outlive the page and the app.
storage::MapFilesDownloader & Downloader()
{
  static auto downloader = storage::GetDownloader();
  return *downloader;
}
}  // namespace

WorldDownload::WorldDownload(Framework & framework, QObject * parent) : QObject(parent), m_framework(framework)
{
  if (FindMissingFiles() && !m_files.empty())
    m_state = Missing;
}

WorldDownload::~WorldDownload() = default;

QString WorldDownload::totalSize() const
{
  return FormatSize(m_totalBytes);
}

double WorldDownload::progress() const
{
  if (m_totalBytes <= 0)
    return 0.0;
  return static_cast<double>(m_doneBytes + m_currentBytes) / m_totalBytes;
}

void WorldDownload::start()
{
  if (m_state == Downloading || m_state == Ready)
    return;
  // After a failure the files may be different, e.g. after freeing some space.
  if (m_state == Failed)
  {
    if (!FindMissingFiles()) return;
    if (m_files.empty()) { ReloadMaps(); SetState(Ready); return; }
  }
  SetState(Downloading);
  DownloadNextFile();
}

void WorldDownload::pause()
{
  if (m_state != Downloading)
    return;
  // Keeps the part already downloaded for start().
  m_request.reset();
  m_currentBytes = 0;
  SetState(Paused);
  emit progressChanged();
}

bool WorldDownload::FindMissingFiles()
{
  m_files.clear();
  m_totalBytes = 0;
  m_doneBytes = 0;
  m_currentBytes = 0;

  using storage::Storage;
  Storage::WorldStatus const status = m_framework.GetStorage().GetForceDownloadWorlds(m_files);
  if (status == Storage::WorldStatus::ERROR_CREATE_FOLDER || status == Storage::WorldStatus::ERROR_MOVE_FILE)
  {
    Fail(Localized("disk_error_title"), Localized("disk_error"));
    return false;
  }
  // Older versions kept the world maps in the root folder; Storage moved them into the versioned one.
  if (status == Storage::WorldStatus::WAS_MOVED)
    ReloadMaps();

  for (auto const & file : m_files)
    m_totalBytes += file.GetRemoteSize();
  if (GetPlatform().GetWritableStorageStatus(m_totalBytes) != Platform::STORAGE_OK)
  {
    Fail(Localized("routing_not_enough_space"), Localized("not_enough_free_space_on_sdcard"));
    return false;
  }
  return true;
}

void WorldDownload::DownloadNextFile()
{
  if (m_files.empty())
  {
    LOG(LINFO, ("World maps downloaded"));
    ReloadMaps();
    SetState(Ready);
    return;
  }

  storage::Storage const & storage = m_framework.GetStorage();
  Downloader().SetDataVersion(storage.GetCurrentDataVersion());
  // The server list comes from the network thread the first time; the request is made on the GUI thread, where
  // the Qt network classes work. A pause meanwhile cancels it, a start meanwhile is served by this same callback.
  QPointer<WorldDownload> self(this);
  QTimer::singleShot(45000, this, [self, generation = ++m_discoveryGeneration] {
    if (self && self->m_state == Downloading && !self->m_request && self->m_discoveryGeneration == generation)
      self->Fail(Localized("connection_failure"), Localized("common_check_internet_connection_dialog"));
  });
  auto const generation = m_discoveryGeneration;
  Downloader().EnsureMetaConfigReady([self, generation]
  {
    GetPlatform().RunTask(Platform::Thread::Gui, [self, generation]
    {
      if (!self || self->m_state != Downloading || self->m_request || self->m_discoveryGeneration != generation)
        return;
      platform::CountryFile const & file = self->m_files.back();
      std::string const fileName = file.GetFileName(MapFileType::Map);
      LOG(LINFO, ("Downloading", fileName));
      storage::Storage const & storage = self->m_framework.GetStorage();
      auto urls = Downloader().MakeUrlListLegacy(fileName);
      if (urls.empty())
      {
        LOG(LWARNING, ("World map download: no mirror URL available"));
        self->Fail(QStringLiteral("Map servers unavailable"), QStringLiteral("No map download server was returned. Check the network and retry."));
        return;
      }
      self->m_request.reset(downloader::HttpRequest::GetFile(
          urls, storage.GetFilePath(file.GetName(), MapFileType::Map),
          file.GetRemoteSize(), [self](downloader::HttpRequest & request)
      {
        if (self)
          self->OnFileFinished(request);
      }, [self](downloader::HttpRequest & request)
      {
        if (!self)
          return;
        self->m_currentBytes = request.GetProgress().m_bytesDownloaded;
        emit self->progressChanged();
      }, 0 /* chunkSize */, false /* doCleanOnCancel */));
    });
  });
}

void WorldDownload::OnFileFinished(downloader::HttpRequest & request)
{
  bool const completed = request.GetStatus() == downloader::DownloadStatus::Completed;
  // Deleted later, not inside its own callback.
  std::shared_ptr<downloader::HttpRequest> finished(m_request.release());
  GetPlatform().RunTask(Platform::Thread::Gui, [finished] {});
  if (!completed)
  {
    LOG(LWARNING, ("World map download failed (status):", request.GetStatus()));
    Fail(Localized("connection_failure"), Localized("common_check_internet_connection_dialog") +
         QStringLiteral(" (download status %1)").arg(static_cast<int>(request.GetStatus())));
    return;
  }

  m_doneBytes += m_files.back().GetRemoteSize();
  m_currentBytes = 0;
  m_files.pop_back();
  emit progressChanged();
  DownloadNextFile();
}

void WorldDownload::ReloadMaps()
{
  // The core only knows the maps that were on disk when it started. On Android the map isn't shown yet at this
  // point; here it is, so it has to draw again, and search has to load the cities of the world map, as at start.
  m_framework.DeregisterAllMaps();
  m_framework.RegisterAllMaps();
  m_framework.GetSearchAPI().InitAfterWorldLoaded();
  m_framework.GetSearchAPI().ClearCaches();
  m_framework.InvalidateRect(mercator::Bounds::FullRect());
}

void WorldDownload::SetState(State state)
{
  if (m_state == state)
    return;
  m_state = state;
  emit stateChanged();
}

void WorldDownload::Fail(QString const & title, QString const & message)
{
  m_errorTitle = title;
  m_errorMessage = message;
  // Also when it was Failed already: the texts may be new.
  m_state = Failed;
  emit stateChanged();
}
}  // namespace sailfish
