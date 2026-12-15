// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include <QStringList>
#include "platform/atlasfish_language.hpp"
#include "sailfish/app_settings.hpp"

#include "sailfish/file_log.hpp"
#include "sailfish/helpers.hpp"

#include "map/framework.hpp"

#include "i18n/string_utf8_multilang.hpp"

#include "platform/measurement_utils.hpp"
#include "platform/platform.hpp"
#include "platform/settings.hpp"

#include <QFileInfo>
#include <QFile>
#include <QStandardPaths>
#include <QUrl>
#include <QVariantMap>

namespace sailfish
{
namespace
{
std::string_view constexpr kMapAppearance = "SailfishMapAppearance";
std::string_view constexpr kZoomButtons = "SailfishZoomButtons";
std::string_view constexpr kKeepScreenOn = "SailfishKeepScreenOn";
std::string_view constexpr kLogging = "AtlasFishPrivateDiagnostics";
std::string_view constexpr kEditsPublicNoticeShown = "SailfishEditsPublicNoticeShown";
// The Android key, without the Sailfish prefix.
std::string_view constexpr kAutoNightInNavigation = "AutoDarkNavigation";
std::string_view constexpr kSearchHistory = "SailfishSearchHistory";
std::string_view constexpr kAutoDownload = "SailfishAutoDownload";
std::string_view constexpr kAutoMapUpdates = "AtlasFishAutoMapUpdates";
std::string_view constexpr kMobileData = "SailfishMobileData";

struct Mode3d
{
  bool m_allow3d;
  bool m_buildings;
};

bool IsOnMobileData()
{
  return Platform::ConnectionStatus() == Platform::EConnectionType::CONNECTION_WWAN;
}

static_assert(AppSettings::PowerEconomyMaximum == static_cast<int>(power_management::Scheme::EconomyMaximum));
static_assert(AppSettings::PowerAuto == static_cast<int>(power_management::Scheme::Auto));

Mode3d Load3dMode(Framework & framework)
{
  Mode3d mode;
  framework.Load3dMode(mode.m_allow3d, mode.m_buildings);
  return mode;
}
}  // namespace

AppSettings::AppSettings(Framework & framework, QObject * parent) : QObject(parent), m_framework(framework) {}

template <class T>
void AppSettings::SaveUiSetting(std::string_view key, T value)
{
  settings::Set(key, value);
  emit changed();
}

void AppSettings::Set3dMode(bool allow3d, bool buildings)
{
  m_framework.Save3dMode(allow3d, buildings);
  m_framework.Allow3dMode(allow3d, buildings);
  emit changed();
}

int AppSettings::mapAppearance() const
{
  return LoadSetting<int>(kMapAppearance, AppearanceAuto);
}

void AppSettings::setMapAppearance(int appearance)
{
  SaveUiSetting(kMapAppearance, appearance);
}

void AppSettings::applyMapAppearance(bool dark)
{
  m_framework.SwitchToMapAppearance(dark ? ::MapAppearance::Dark : ::MapAppearance::Light);
}

int AppSettings::units() const
{
  return static_cast<int>(measurement_utils::GetMeasurementUnits());
}

void AppSettings::setUnits(int units)
{
  settings::Set(settings::kMeasurementUnits, static_cast<measurement_utils::Units>(units));
  m_framework.SetupMeasurementSystem();
  emit changed();
}

bool AppSettings::zoomButtons() const
{
  return LoadSetting(kZoomButtons, false);
}

void AppSettings::setZoomButtons(bool enabled)
{
  SaveUiSetting(kZoomButtons, enabled);
}

qreal AppSettings::fontScale() const
{
  return m_framework.LoadFontScaleFactor();
}

void AppSettings::setFontScale(qreal scale)
{
  m_framework.SetFontScaleFactor(scale);
  emit changed();
}

bool AppSettings::transliteration() const
{
  return m_framework.LoadTransliteration();
}

void AppSettings::setTransliteration(bool enabled)
{
  m_framework.SaveTransliteration(enabled);
  m_framework.AllowTransliteration(enabled);
  emit changed();
}

bool AppSettings::keepScreenOn() const
{
  return LoadSetting(kKeepScreenOn, false);
}

void AppSettings::setKeepScreenOn(bool enabled)
{
  SaveUiSetting(kKeepScreenOn, enabled);
}

// static
bool AppSettings::IsSearchHistoryEnabled()
{
  return LoadSetting(kSearchHistory, true);
}

bool AppSettings::searchHistory() const
{
  return IsSearchHistoryEnabled();
}

void AppSettings::setSearchHistory(bool enabled)
{
  // Turning the history off forgets it.
  if (!enabled)
    m_framework.GetSearchAPI().ClearSearchHistory();
  SaveUiSetting(kSearchHistory, enabled);
}

bool AppSettings::onlinePostcodes() const
{
  return LoadSetting("AtlasFishOnlinePostcodes", true);
}

void AppSettings::setOnlinePostcodes(bool enabled)
{
  SaveUiSetting("AtlasFishOnlinePostcodes", enabled);
}

QString AppSettings::interfaceLanguage() const
{
  std::string value;
  settings::Get("AtlasFishInterfaceLanguage", value);
  return QString::fromStdString(cmf_locale::CanonicalChoice(value));
}

void AppSettings::setInterfaceLanguage(QString const & code)
{
  auto const canonical = cmf_locale::CanonicalChoice(code.toStdString());
  if (canonical.empty() || cmf_locale::Supported(canonical)) SaveUiSetting("AtlasFishInterfaceLanguage", canonical);
}

QString AppSettings::mapLanguage() const
{
  return QString::fromStdString(localisation::GetMapLanguageCode());
}

void AppSettings::setMapLanguage(QString const & code)
{
  m_framework.SetCustomMapLanguageCode(code.toStdString());
  emit changed();
}

QString AppSettings::mapLanguageName() const
{
  auto const code = localisation::GetMapLanguageCode();
  auto const name = localisation::GetLanguageNameByLanguageCode(code);
  return name.empty() ? QString::fromStdString(code) : ToQString(name);
}

QVariantList AppSettings::mapLanguages() const
{
  QVariantList languages;
  for (auto const & lang : SortedLanguages())
  {
    QVariantMap item;
    item["code"] = ToQString(lang.m_languageCode);
    item["name"] = ToQString(lang.m_name);
    languages.append(item);
  }
  return languages;
}

bool AppSettings::buildings3d() const
{
  return Load3dMode(m_framework).m_buildings;
}

void AppSettings::setBuildings3d(bool enabled)
{
  Set3dMode(Load3dMode(m_framework).m_allow3d, enabled);
}

bool AppSettings::perspectiveView() const
{
  return Load3dMode(m_framework).m_allow3d;
}

void AppSettings::setPerspectiveView(bool enabled)
{
  Set3dMode(enabled, Load3dMode(m_framework).m_buildings);
}

bool AppSettings::editsPublicNoticeShown() const
{
  return LoadSetting(kEditsPublicNoticeShown, false);
}

void AppSettings::setEditsPublicNoticeShown(bool shown)
{
  SaveUiSetting(kEditsPublicNoticeShown, shown);
}

bool AppSettings::logging() const
{
  return file_log::IsEnabled();
}

void AppSettings::setLogging(bool enabled)
{
  file_log::Enable(enabled);
  SaveUiSetting(kLogging, enabled);
}

QString AppSettings::logUrl() const
{
  return QUrl::fromLocalFile(file_log::Path()).toString();
}

qint64 AppSettings::logSize() const
{
  return QFileInfo(file_log::Path()).size();
}

// static
void AppSettings::InitLogging()
{
  auto const cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
  if (!cache.isEmpty()) {
    QFile::remove(cache + QStringLiteral("/logs/atlasfish.log"));
    QFile::remove(cache + QStringLiteral("/logs/atlasfish.log.1"));
  }
  file_log::Enable(LoadSetting(kLogging, false));
}

bool AppSettings::autoNightInNavigation() const
{
  return LoadSetting(kAutoNightInNavigation, false);
}

void AppSettings::setAutoNightInNavigation(bool enabled)
{
  SaveUiSetting(kAutoNightInNavigation, enabled);
}

bool AppSettings::autoZoom() const
{
  return m_framework.LoadAutoZoom();
}

void AppSettings::setAutoZoom(bool enabled)
{
  m_framework.AllowAutoZoom(enabled);
  m_framework.SaveAutoZoom(enabled);
  emit changed();
}

// static
bool AppSettings::IsAutoDownloadEnabled()
{
  return LoadSetting(kAutoDownload, true);
}

bool AppSettings::IsOnWifi()
{
  return Platform::ConnectionStatus() == Platform::EConnectionType::CONNECTION_WIFI;
}

void AppSettings::setAutoDownload(bool enabled)
{
  SaveUiSetting(kAutoDownload, enabled);
}

bool AppSettings::autoMapUpdates() const
{
  return LoadSetting(kAutoMapUpdates, false);
}

void AppSettings::setAutoMapUpdates(bool enabled)
{
  SaveUiSetting(kAutoMapUpdates, enabled);
}

int AppSettings::mobileData() const
{
  return LoadSetting(kMobileData, static_cast<int>(MobileDataAsk));
}

void AppSettings::setMobileData(int mobileData)
{
  SaveUiSetting(kMobileData, mobileData);
}

int AppSettings::downloadPermission() const
{
  if (!IsOnMobileData())
    return DownloadAllowed;
  switch (mobileData())
  {
  case MobileDataAlways: return DownloadAllowed;
  case MobileDataNever: return DownloadDenied;
  default: return DownloadAsk;
  }
}

void AppSettings::confirmDownload()
{
  // The core's automatic retries may use cellular data then too, for an hour; they never do when it is denied.
  if (IsOnMobileData())
    m_framework.GetDownloadingPolicy().EnableCellularDownload(true);
}

int AppSettings::powerScheme() const
{
  return static_cast<int>(m_framework.GetPowerManager().GetScheme());
}

void AppSettings::setPowerScheme(int scheme)
{
  m_framework.GetPowerManager().SetScheme(static_cast<power_management::Scheme>(scheme));
  emit changed();
}

int AppSettings::speedCamerasMode() const
{
  return static_cast<int>(m_framework.GetRoutingManager().GetSpeedCamManager().GetMode());
}

void AppSettings::setSpeedCamerasMode(int mode)
{
  m_framework.GetRoutingManager().GetSpeedCamManager().SetMode(static_cast<routing::SpeedCameraManagerMode>(mode));
  emit changed();
}

bool AppSettings::showBookmarkLabels() const
{
  return Framework::GetShowBookmarkLabels();
}

void AppSettings::setShowBookmarkLabels(bool show)
{
  m_framework.SetShowBookmarkLabels(show);
  emit changed();
}

QString AppSettings::donateUrl() const
{
  // The server can set another page, like on Android and iOS.
  std::string url;
  if (settings::Get(settings::kDonateUrl, url) && !url.empty())
    return QString::fromStdString(url);
  return QStringLiteral("https://comaps.app/donate/");
}
}  // namespace sailfish
