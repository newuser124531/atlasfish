// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#pragma once

#include "platform/country_file.hpp"

#include <QObject>
#include <QString>

#include <cstdint>
#include <memory>
#include <vector>

class Framework;

namespace downloader
{
class HttpRequest;
}  // namespace downloader

namespace sailfish
{
// The world overview maps (World and WorldCoasts), which the RPM doesn't bundle, like the F-Droid and web builds of
// CoMaps Android. They are downloaded at the first start before the map is used, as in Android's
// DownloadResourcesLegacyActivity: one file after the other, then the maps are registered again.
class WorldDownload : public QObject
{
  Q_OBJECT
  Q_PROPERTY(State state READ state NOTIFY stateChanged)
  // The download size of the missing maps, as text.
  Q_PROPERTY(QString totalSize READ totalSize NOTIFY stateChanged)
  // 0 to 1, over all the files.
  Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
  // Set in the Failed state.
  Q_PROPERTY(QString errorTitle READ errorTitle NOTIFY stateChanged)
  Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY stateChanged)

public:
  enum State
  {
    Ready,  // Nothing missing (any more).
    Missing,
    Downloading,
    Paused,
    Failed
  };
  Q_ENUM(State)

  explicit WorldDownload(Framework & framework, QObject * parent = nullptr);
  ~WorldDownload() override;

  State state() const { return m_state; }
  QString totalSize() const;
  double progress() const;
  QString errorTitle() const { return m_errorTitle; }
  QString errorMessage() const { return m_errorMessage; }

  // Also continues after pause() and tries again after a failure.
  Q_INVOKABLE void start();
  Q_INVOKABLE void pause();

signals:
  void stateChanged();
  void progressChanged();

private:
  // Finds the missing files, false (and Failed) if they can't be saved.
  bool FindMissingFiles();
  void DownloadNextFile();
  void OnFileFinished(downloader::HttpRequest & request);
  // Makes the core use the world maps that are now on disk.
  void ReloadMaps();
  void SetState(State state);
  void Fail(QString const & title, QString const & message);

  Framework & m_framework;
  std::unique_ptr<downloader::HttpRequest> m_request;
  // The last one is downloaded first and removed when done.
  std::vector<platform::CountryFile> m_files;
  uint64_t m_discoveryGeneration = 0;
  int64_t m_totalBytes = 0;
  int64_t m_doneBytes = 0;
  int64_t m_currentBytes = 0;
  State m_state = Ready;
  QString m_errorTitle;
  QString m_errorMessage;
};
}  // namespace sailfish
