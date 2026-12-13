// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include "sailfish/helpers.hpp"

#include "map/bookmark_manager.hpp"

#include "ge0/url_generator.hpp"

#include "kml/type_utils.hpp"
#include "kml/types.hpp"

#include "indexer/categories_holder.hpp"

#include "i18n/duration.hpp"

#include "platform/distance.hpp"
#include "platform/duration.hpp"
#include "platform/localization.hpp"
#include "platform/measurement_utils.hpp"

#include "base/assert.hpp"
#include "base/string_utils.hpp"

#include <QGuiApplication>
#include <QInputMethod>
#include <QLocale>
#include <QRegularExpression>
#include <QTime>

#include <algorithm>
#include <iterator>

#include <MDConfItem>

namespace sailfish
{
QString Localized(QString const & key, QStringList const & args)
{
  QString actualKey = key;
  QStringList displayArgs = args;
  bool const counted = key == QStringLiteral("cmf_ui_journeys_count") || key == QStringLiteral("cmf_ui_routes_count") ||
                       key == QStringLiteral("cmf_ui_transfers");
  bool const numeric = counted || key == QStringLiteral("cmf_ui_minutes") ||
                       key == QStringLiteral("cmf_ui_walking_minutes") || key == QStringLiteral("cmf_ui_stops");
  if (numeric && !args.isEmpty())
  {
    bool ok = false;
    auto const count = args[0].toLongLong(&ok);
    if (ok && count >= 0)
    {
      if (counted && count == 1) actualKey += QStringLiteral("_one");
      displayArgs[0] = QLocale().toString(count);
    }
  }
  QString s = QString::fromStdString(platform::GetLocalizedString(actualKey.toStdString()));
  for (int i = 0; i < displayArgs.size(); ++i)
  {
    s.replace(QStringLiteral("%%1$@").arg(i + 1), displayArgs[i]);
    s.replace(QStringLiteral("%%1$s").arg(i + 1), displayArgs[i]);
    s.replace(QStringLiteral("%%1$d").arg(i + 1), displayArgs[i]);
  }
  if (!displayArgs.isEmpty())
    s.replace(QStringLiteral("%@"), displayArgs[0]).replace(QStringLiteral("%d"), displayArgs[0]);
  return s;
}

QString ShareText(ms::LatLon const & point, double zoom, std::string const & name, bool myPosition)
{
  // A comaps.at link and a geo: URI, like the CoMaps Android app.
  std::string link = ge0::GenerateShortShowMapUrl(point.m_lat, point.m_lon, zoom, name);
  std::string const kSchema = "comaps://";
  if (link.rfind(kSchema, 0) == 0)
    link = "https://comaps.at/" + link.substr(kSchema.size());

  // Without the zoom and repeated coordinates, which make the link look scary.
  std::string geoUri = ge0::GenerateGeoUri(point.m_lat, point.m_lon, zoom, name);
  geoUri = geoUri.substr(0, geoUri.find('?'));

  QStringList const args = {QString::fromStdString(link), QString::fromStdString(geoUri)};
  return Localized(myPosition ? "my_position_share_email" : "bookmark_share_email_subject", args);
}

QString ToQString(std::string_view s)
{
  return QString::fromUtf8(s.data(), static_cast<int>(s.size()));
}

std::string GetInputLocale()
{
  std::string locale = QGuiApplication::inputMethod()->locale().name().replace('_', '-').toStdString();
  if (CategoriesHolder::MapLocaleToInteger(locale) == CategoriesHolder::kUnsupportedLocaleCode)
  {
    locale = locale.substr(0, locale.find('-'));
    if (CategoriesHolder::MapLocaleToInteger(locale) == CategoriesHolder::kUnsupportedLocaleCode)
      locale = "en";
  }
  return locale;
}

std::vector<localisation::Language> SortedLanguages()
{
  auto languages = localisation::GetSupportedLanguages(false /* isIncludingServiceLanguages */);
  std::sort(languages.begin(), languages.end(), [](auto const & a, auto const & b) { return a.m_name < b.m_name; });
  return languages;
}

QString ColorName(dp::Color const & color)
{
  return QStringLiteral("#%1").arg(color.GetRGBA() >> 8, 6, 16, QLatin1Char('0'));
}

QStringList PresetColors()
{
  QStringList colors;
  for (auto const preset : kml::kOrderedPredefinedColors)
    colors.append(ColorName(kml::ColorFromPredefinedColor(preset)));
  return colors;
}

dp::Color PresetColor(int index)
{
  auto const & presets = kml::kOrderedPredefinedColors;
  ASSERT(index >= 0 && index < static_cast<int>(presets.size()), (index));
  return kml::ColorFromPredefinedColor(presets[static_cast<size_t>(index)]);
}

int PresetIndex(dp::Color const & color)
{
  auto const & presets = kml::kOrderedPredefinedColors;
  auto const it = std::find_if(presets.begin(), presets.end(), [&color](kml::PredefinedColor preset)
  { return kml::ColorFromPredefinedColor(preset).GetRGBA() == color.GetRGBA(); });
  return it != presets.end() ? static_cast<int>(std::distance(presets.begin(), it)) : -1;
}

bool IsSavedUserItem(BookmarkManager const & manager, uint64_t id, bool isTrack)
{
  if (isTrack)
    return id != kml::kInvalidTrackId && manager.HasTrack(id);
  return BookmarkManager::IsBookmark(id) && manager.HasBookmark(id);
}

dp::Color BookmarkColor(Bookmark const & bookmark)
{
  return kml::ColorFromPredefinedColor(bookmark.GetColor());
}

void MoveItems(BookmarkManager & manager, std::vector<uint64_t> const & marks, std::vector<uint64_t> const & tracks,
               uint64_t listId)
{
  auto session = manager.GetEditSession();
  for (auto const id : marks)
    if (auto const * bookmark = manager.GetBookmark(id); bookmark && bookmark->GetGroupId() != listId)
      session.MoveBookmark(id, bookmark->GetGroupId(), listId);
  for (auto const id : tracks)
    if (auto const * track = manager.GetTrack(id); track && track->GetGroupId() != listId)
      session.MoveTrack(id, track->GetGroupId(), listId);
}

void SetItemsColor(BookmarkManager & manager, std::vector<uint64_t> const & marks,
                   std::vector<uint64_t> const & tracks, int colorIndex)
{
  auto const & presets = kml::kOrderedPredefinedColors;
  ASSERT(colorIndex >= 0 && colorIndex < static_cast<int>(presets.size()), (colorIndex));
  auto session = manager.GetEditSession();
  for (auto const id : marks)
    if (auto * bookmark = session.GetBookmarkForEdit(id))
      bookmark->SetColor(presets[static_cast<size_t>(colorIndex)]);
  for (auto const id : tracks)
    if (manager.HasTrack(id))
      session.ChangeTrackColor(id, PresetColor(colorIndex));
}

QString FormatDuration(long seconds)
{
  return QString::fromStdString(platform::GetPlatformLocalizedString(platform::Duration(static_cast<unsigned long>(seconds))));
}

bool Is24HourClock()
{
  // Never destroyed: dconf may be gone at exit.
  static auto const * timeFormat = new MDConfItem(QStringLiteral("/sailfish/i18n/lc_timeformat24h"));
  QString const setting = timeFormat->value().toString();
  if (setting.isEmpty())
    return !QLocale::system().timeFormat(QLocale::ShortFormat).contains("ap", Qt::CaseInsensitive);
  return setting == "24";
}

QString FormatTime(QTime const & time)
{
  return QLocale().toString(time, Is24HourClock() ? QStringLiteral("HH:mm") : QStringLiteral("h:mm AP"));
}

QString FormatSize(qint64 bytes)
{
  qint64 constexpr kMb = 1024 * 1024;
  qint64 constexpr kGb = 1024 * kMb;
  if (bytes < kGb)
    return QLocale().toString(std::max<qint64>(1, (bytes + kMb / 2) / kMb)) + ' ' + Localized("mb");
  return QLocale().toString(static_cast<double>(bytes) / kGb, 'f', 1) + ' ' + Localized("gb");
}

QString FormatSpeed(double metersPerSecond)
{
  auto const units = measurement_utils::GetMeasurementUnits();
  return QString::fromStdString(measurement_utils::FormatSpeedNumeric(metersPerSecond, units) + " " +
                                platform::GetLocalizedSpeedUnits(units));
}

QString FormatAltitude(double meters)
{
  return QStringLiteral("▲") + QString::fromStdString(platform::Distance::FormatAltitude(meters));
}

QString FormatLatLon(double lat, double lon)
{
  return QString::fromStdString(measurement_utils::FormatLatLon(lat, lon, true /* withComma */, 5));
}

QString JoinDetails(QStringList const & parts)
{
  return parts.join(QStringLiteral(" • "));
}

QString UserStyledText(std::string const & text)
{
  if (strings::IsHTML(text))
  {
    static QRegularExpression const kImage(QStringLiteral("<\\s*img\\b[^>]*>"),
                                           QRegularExpression::CaseInsensitiveOption);
    return QString::fromStdString(text).remove(kImage);
  }
  return QString::fromStdString(text).toHtmlEscaped().replace('\n', QStringLiteral("<br>"));
}
}  // namespace sailfish
