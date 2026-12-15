// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

#include <string_view>

class Framework;

namespace sailfish
{
// Core settings go through the Framework; UI only ones are kept in the same settings file.
class AppSettings : public QObject
{
  Q_OBJECT
  // MapAppearance; Auto follows the Sailfish ambience.
  Q_PROPERTY(int mapAppearance READ mapAppearance WRITE setMapAppearance NOTIFY changed)
  // measurement_utils::Units: 0 metric, 1 imperial.
  Q_PROPERTY(int units READ units WRITE setUnits NOTIFY changed)
  Q_PROPERTY(bool zoomButtons READ zoomButtons WRITE setZoomButtons NOTIFY changed)
  // Of the map labels, 1 to 4 in steps of 0.25 like the CoMaps apps.
  Q_PROPERTY(qreal fontScale READ fontScale WRITE setFontScale NOTIFY changed)
  Q_PROPERTY(bool transliteration READ transliteration WRITE setTransliteration NOTIFY changed)
  Q_PROPERTY(bool keepScreenOn READ keepScreenOn WRITE setKeepScreenOn NOTIFY changed)
  Q_PROPERTY(bool searchHistory READ searchHistory WRITE setSearchHistory NOTIFY changed)
  Q_PROPERTY(bool onlinePostcodes READ onlinePostcodes WRITE setOnlinePostcodes NOTIFY changed)
  Q_PROPERTY(QString interfaceLanguage READ interfaceLanguage WRITE setInterfaceLanguage NOTIFY changed)
  Q_PROPERTY(QString mapLanguage READ mapLanguage WRITE setMapLanguage NOTIFY changed)
  Q_PROPERTY(QString mapLanguageName READ mapLanguageName NOTIFY changed)
  // Map languages as {code, name}.
  Q_PROPERTY(QVariantList mapLanguages READ mapLanguages CONSTANT)
  Q_PROPERTY(QString donateUrl READ donateUrl CONSTANT)
  Q_PROPERTY(bool buildings3d READ buildings3d WRITE setBuildings3d NOTIFY changed)
  Q_PROPERTY(bool autoDownload READ autoDownload WRITE setAutoDownload NOTIFY changed)
  Q_PROPERTY(bool autoMapUpdates READ autoMapUpdates WRITE setAutoMapUpdates NOTIFY changed)
  // MobileData: map downloads over a cellular connection.
  Q_PROPERTY(int mobileData READ mobileData WRITE setMobileData NOTIFY changed)
  Q_PROPERTY(bool perspectiveView READ perspectiveView WRITE setPerspectiveView NOTIFY changed)
  Q_PROPERTY(bool autoZoom READ autoZoom WRITE setAutoZoom NOTIFY changed)
  // Dark map while navigating at night, see Routing::darkOutside.
  Q_PROPERTY(bool autoNightInNavigation READ autoNightInNavigation WRITE setAutoNightInNavigation NOTIFY changed)
  // The file log that "Report a bug" shares.
  Q_PROPERTY(bool logging READ logging WRITE setLogging NOTIFY changed)
  Q_PROPERTY(QString logUrl READ logUrl CONSTANT)
  Q_PROPERTY(bool editsPublicNoticeShown READ editsPublicNoticeShown WRITE setEditsPublicNoticeShown NOTIFY changed)
  // PowerScheme.
  Q_PROPERTY(int powerScheme READ powerScheme WRITE setPowerScheme NOTIFY changed)
  // routing::SpeedCameraManagerMode.
  Q_PROPERTY(int speedCamerasMode READ speedCamerasMode WRITE setSpeedCamerasMode NOTIFY changed)
  Q_PROPERTY(bool showBookmarkLabels READ showBookmarkLabels WRITE setShowBookmarkLabels NOTIFY changed)

public:
  enum MapAppearance
  {
    AppearanceAuto,
    AppearanceLight,
    AppearanceDark,
    // Light from dawn till dusk.
    AppearanceScheduled
  };
  Q_ENUM(MapAppearance)

  enum MobileData
  {
    MobileDataAsk,
    MobileDataAlways,
    MobileDataNever
  };
  Q_ENUM(MobileData)

  // Mirrors power_management::Scheme.
  enum PowerScheme
  {
    PowerNone,
    PowerNormal,
    PowerEconomyMedium,
    PowerEconomyMaximum,
    PowerAuto
  };
  Q_ENUM(PowerScheme)

  enum DownloadPermission
  {
    DownloadAllowed,
    DownloadAsk,
    DownloadDenied
  };
  Q_ENUM(DownloadPermission)

  explicit AppSettings(Framework & framework, QObject * parent = nullptr);

  int mapAppearance() const;
  void setMapAppearance(int appearance);
  int units() const;
  void setUnits(int units);
  bool zoomButtons() const;
  void setZoomButtons(bool enabled);
  qreal fontScale() const;
  void setFontScale(qreal scale);
  bool transliteration() const;
  void setTransliteration(bool enabled);
  bool keepScreenOn() const;
  void setKeepScreenOn(bool enabled);
  bool searchHistory() const;
  void setSearchHistory(bool enabled);
  bool onlinePostcodes() const;
  void setOnlinePostcodes(bool enabled);
  QString interfaceLanguage() const;
  void setInterfaceLanguage(QString const & code);
  QString mapLanguage() const;
  void setMapLanguage(QString const & code);
  QString mapLanguageName() const;
  QVariantList mapLanguages() const;
  QString donateUrl() const;
  bool buildings3d() const;
  void setBuildings3d(bool enabled);
  bool autoDownload() const { return IsAutoDownloadEnabled(); }
  void setAutoDownload(bool enabled);
  bool autoMapUpdates() const;
  void setAutoMapUpdates(bool enabled);
  int mobileData() const;
  void setMobileData(int mobileData);
  bool perspectiveView() const;
  void setPerspectiveView(bool enabled);
  bool autoZoom() const;
  void setAutoZoom(bool enabled);
  bool autoNightInNavigation() const;
  void setAutoNightInNavigation(bool enabled);
  bool logging() const;
  void setLogging(bool enabled);
  QString logUrl() const;
  bool editsPublicNoticeShown() const;
  void setEditsPublicNoticeShown(bool shown);
  int powerScheme() const;
  void setPowerScheme(int scheme);
  int speedCamerasMode() const;
  void setSpeedCamerasMode(int mode);
  bool showBookmarkLabels() const;
  void setShowBookmarkLabels(bool show);

  // Read when shown: the file grows without a change signal.
  Q_INVOKABLE qint64 logSize() const;
  // The mobileData setting applies only to cellular connections.
  Q_INVOKABLE int downloadPermission() const;
  // Before a download the permission allows, or the user agreed to.
  Q_INVOKABLE void confirmDownload();
  Q_INVOKABLE void applyMapAppearance(bool dark);

  static void InitLogging();
  static bool IsSearchHistoryEnabled();
  static bool IsAutoDownloadEnabled();
  // Automatic map downloads only run on Wi-Fi.
  static bool IsOnWifi();

signals:
  void changed();

private:
  // Saves a UI only setting, next to the core ones.
  template <class T>
  void SaveUiSetting(std::string_view key, T value);
  void Set3dMode(bool allow3d, bool buildings);

  Framework & m_framework;
};
}  // namespace sailfish
