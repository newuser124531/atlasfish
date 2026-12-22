// Modified by AtlasFish contributors (2026).
#include "sailfish/place_page.hpp"

#include "sailfish/countries_model.hpp"
#include "sailfish/elevation.hpp"
#include "sailfish/helpers.hpp"
#include "sailfish/opening_hours_editor.hpp"

#include "map/bookmark_helpers.hpp"
#include "map/bookmark_manager.hpp"
#include "map/elevation_info.hpp"
#include "map/framework.hpp"
#include "map/place_page_info.hpp"
#include "map/routing_mark.hpp"
#include "map/track.hpp"

#include "kml/type_utils.hpp"
#include "kml/types.hpp"

#include "ge0/url_generator.hpp"

#include "indexer/classificator.hpp"
#include "indexer/feature_charge_sockets.hpp"
#include "indexer/feature_utils.hpp"
#include "indexer/reviews_display.hpp"
#include "sailfish/review_controller.hpp"
#include <QUrlQuery>
#include "indexer/validate_and_format_contacts.hpp"

#include "editor/opening_hours_ui.hpp"
#include "editor/review.hpp"
#include "editor/ui2oh.hpp"

#include "3party/opening_hours/opening_hours.hpp"

#include "routing/routing_options.hpp"

#include "storage/storage.hpp"

#include "platform/distance.hpp"
#include "platform/localization.hpp"
#include "platform/platform.hpp"
#include "platform/settings.hpp"

#include "geometry/angles.hpp"
#include "geometry/mercator.hpp"

#include "base/assert.hpp"
#include "base/logging.hpp"
#include "base/math.hpp"

#include <QColor>
#include <QDateTime>
#include <QLocale>
#include <QPointer>
#include <QRegularExpression>
#include <QUrl>
#include <QVariantMap>

#include <array>
#include <cmath>
#include <ctime>

namespace sailfish
{
namespace
{
using feature::Metadata;

// Same setting and default as the desktop place page.
std::string_view constexpr kCoordinatesFormatSetting = "CoordinatesFormat";

// The week from today, grouping days with the same hours.
QVariantList MakeWeekSchedule(editor::ui::TimeTableSet & tts)
{
  std::vector<editor::ui::TimeTable> tables;
  for (size_t i = 0; i < tts.Size(); ++i)
    tables.push_back(tts.Get(i));
  // osmoh::Weekday counts from Sunday = 1, Qt from Monday = 1.
  int const today = QDate::currentDate().dayOfWeek() % 7 + 1;
  std::vector<int> week;
  for (int i = 0; i < 7; ++i)
    week.push_back((today - 1 + i) % 7 + 1);
  auto const find = [&tables](int day) -> editor::ui::TimeTable const *
  {
    for (auto const & tt : tables)
      if (tt.GetOpeningDays().count(static_cast<osmoh::Weekday>(day)))
        return &tt;
    return nullptr;
  };

  QVariantList schedule;
  for (size_t i = 0; i < week.size(); ++i)
  {
    size_t const first = i;
    auto const * tt = find(week[i]);
    if (tt)
    {
      while (i + 1 < week.size() && tt->GetOpeningDays().count(static_cast<osmoh::Weekday>(week[i + 1])))
        ++i;
    }
    else
    {
      // Closed days run until the next open one.
      while (i + 1 < week.size() && !find(week[i + 1]))
        ++i;
    }
    QString days = ShortDayName(week[first]);
    if (i != first)
      days += "-" + ShortDayName(week[i]);
    QString hours = !tt                     ? Localized("day_off")
                  : tt->IsTwentyFourHours() ? Localized("editor_time_allday")
                                            : FormatShifts(*tt, "\n", true /* namedNoonMidnight */);
    if (hours.isEmpty())
      hours = Localized("day_off");
    schedule.append(QVariantMap{{"days", days}, {"hours", hours}, {"today", first == 0}});
  }
  return schedule;
}

// The formats the coordinates cycle through, in the order of CoMaps Android.
std::array constexpr kCoordinatesFormats = {
    place_page::CoordinatesFormat::LatLonDMS, place_page::CoordinatesFormat::LatLonDecimal,
    place_page::CoordinatesFormat::OLCFull,   place_page::CoordinatesFormat::UTM,
    place_page::CoordinatesFormat::MGRS,      place_page::CoordinatesFormat::OSMLink};

// The index of the chosen format in kCoordinatesFormats.
size_t SavedCoordinatesFormatIndex()
{
  auto const saved = static_cast<place_page::CoordinatesFormat>(
      LoadSetting(kCoordinatesFormatSetting, static_cast<int32_t>(place_page::CoordinatesFormat::LatLonDecimal)));
  for (size_t i = 0; i < kCoordinatesFormats.size(); ++i)
    if (kCoordinatesFormats[i] == saved)
      return i;
  return 1;  // LatLonDecimal
}

// The point of a track at a distance from its start, for the mark of the elevation chart.
m2::PointD TrackPointAtDistance(ElevationInfo const & elevation, double distance)
{
  auto const & points = elevation.GetPoints();
  ASSERT(!points.empty(), ());
  for (size_t i = 1; i < points.size(); ++i)
  {
    if (distance > points[i].m_distance)
      continue;
    auto const & from = points[i - 1];
    auto const & to = points[i];
    double const length = to.m_distance - from.m_distance;
    double const t = length > 0 ? (distance - from.m_distance) / length : 0;
    return from.m_point.GetPoint() + (to.m_point.GetPoint() - from.m_point.GetPoint()) * t;
  }
  return points.back().m_point.GetPoint();
}

// Steps and gates have no routing option.
int RoadToAvoid(RoadWarningMarkType type)
{
  switch (type)
  {
  case RoadWarningMarkType::Toll: return routing::RoutingOptions::Toll;
  case RoadWarningMarkType::Ferry: return routing::RoutingOptions::Ferry;
  case RoadWarningMarkType::Dirty: return routing::RoutingOptions::Dirty;
  default: return 0;
  }
}

void AddDetail(QVariantList & details, QString const & icon, QString const & text, QString const & url = {})
{
  if (!text.isEmpty())
    details.append(QVariantMap{{"icon", icon}, {"text", text}, {"url", url}});
}

void AddWebsite(QVariantList & details, place_page::Info const & info, char const * icon, Metadata::EType type,
                QString const & text = {})
{
  QString const url = ToQString(info.GetMetadata(type));
  if (url.isEmpty())
    return;
  // Decoded only for display: e.g. %26 in a query must stay encoded for the link.
  static QRegularExpression const kSchemeAndTrailingSlash(QStringLiteral("^https?://|/$"));
  AddDetail(details, icon,
            text.isEmpty() ? QUrl::fromPercentEncoding(url.toUtf8()).remove(kSchemeAndTrailingSlash) : text,
            url.contains("://") ? url : "https://" + url);
}

void AddContactDetails(QVariantList & details, place_page::Info const & info)
{
  AddWebsite(details, info, "image://theme/icon-m-website", Metadata::FMD_WEBSITE);
  AddWebsite(details, info, "editor/ic_website_menu.svg", Metadata::FMD_WEBSITE_MENU, Localized("view_menu"));
  for (auto const & phone : ToQString(info.GetMetadata(Metadata::FMD_PHONE_NUMBER)).split(';', QString::SkipEmptyParts))
    AddDetail(details, "image://theme/icon-m-phone", phone.trimmed(), "tel:" + phone.trimmed());
  if (auto const email = ToQString(info.GetMetadata(Metadata::FMD_EMAIL)); !email.isEmpty())
    AddDetail(details, "image://theme/icon-m-mail", email, "mailto:" + email);
  std::pair<Metadata::EType, char const *> constexpr kSocial[] = {{Metadata::FMD_CONTACT_FACEBOOK, "ic_facebook.svg"},
                                                                  {Metadata::FMD_CONTACT_INSTAGRAM, "ic_instagram.svg"},
                                                                  {Metadata::FMD_CONTACT_TWITTER, "ic_twitterx.svg"},
                                                                  {Metadata::FMD_CONTACT_FEDIVERSE, "ic_fediverse.svg"},
                                                                  {Metadata::FMD_CONTACT_BLUESKY, "ic_bluesky.svg"},
                                                                  {Metadata::FMD_CONTACT_VK, "ic_vk.svg"},
                                                                  {Metadata::FMD_CONTACT_LINE, "ic_line.svg"}};
  for (auto const & [type, icon] : kSocial)
  {
    auto const value = info.GetMetadata(type);
    if (!value.empty())
      AddDetail(details, QStringLiteral("editor/%1").arg(icon), ToQString(value),
                QString::fromStdString(osm::socialContactToURL(type, value)));
  }
  if (auto const commons = info.GetMetadata(Metadata::FMD_WIKIMEDIA_COMMONS); !commons.empty())
  {
    AddDetail(details, "placepage/ic_wikimedia_commons.svg", Localized("wikimedia_commons"),
              QString::fromStdString(Metadata::ToWikimediaCommonsURL(std::string(commons))));
  }
  // A street-level picture of the place.
  if (auto const panoramax = info.GetMetadata(Metadata::FMD_PANORAMAX); !panoramax.empty())
  {
    AddDetail(details, "placepage/ic_panoramax.svg", Localized("panoramax"),
              QString::fromStdString(osm::socialContactToURL(Metadata::FMD_PANORAMAX, panoramax)));
  }
}

// The capacity_disabled and capacity_charging tags: yes, no or a number of parking spaces.
QString SpacesText(std::string_view value, char const * yesKey, char const * noKey, char const * countKey)
{
  if (value.empty())
    return {};
  if (value == "yes")
    return Localized(yesKey);
  if (value == "no")
    return Localized(noKey);
  return Localized(countKey, {ToQString(value)});
}

void AddAmenityDetails(QVariantList & details, place_page::Info const & info)
{
  if (auto const level = info.GetMetadata(Metadata::FMD_LEVEL); !level.empty())
    AddDetail(details, "image://theme/icon-m-levels", Localized("level_value_generic", {ToQString(level)}));
  if (auto const capacity = info.GetMetadata(Metadata::FMD_CAPACITY); !capacity.empty())
    AddDetail(details, "placepage/ic_capacity_white.svg", Localized("capacity", {ToQString(capacity)}));
  if (auto const rooms = info.GetMetadata(Metadata::FMD_ROOMS); !rooms.empty())
    AddDetail(details, "placepage/ic_bed.svg", Localized("rooms", {ToQString(rooms)}));
  // A fee as tagged, like "2 EUR/hour".
  AddDetail(details, "placepage/ic_charge.svg", ToQString(info.GetMetadata(Metadata::FMD_CHARGE)));
  // Values map to classificator types like wheelchair-yes.
  if (auto const wheelchair = info.GetMetadata(Metadata::FMD_WHEELCHAIR); !wheelchair.empty())
    AddDetail(details, "placepage/ic_wheelchair_white.svg",
              QString::fromStdString(platform::GetLocalizedTypeName(std::string(wheelchair))));
  AddDetail(details, "placepage/ic_wheelchair_white.svg",
            SpacesText(info.GetMetadata(Metadata::FMD_CAPACITY_DISABLED), "capacity_disabled_yes",
                       "capacity_disabled_no", "capacity_disabled"));
  AddDetail(details, "placepage/ic_bookmark_charging_station.svg",
            SpacesText(info.GetMetadata(Metadata::FMD_CAPACITY_CHARGING), "capacity_charging_yes",
                       "capacity_charging_no", "capacity_charging"));
  if (auto const internet = info.GetInternet(); internet != feature::Internet::Unknown)
    AddDetail(details, "image://theme/icon-m-wlan",
              Localized(internet == feature::Internet::No ? "no_available" : "yes_available"));
  // An ATM inside a bank or a shop.
  if (feature::HasAtm(info.GetTypes()))
    AddDetail(details, "categories/ic_category_atm.svg",
              QString::fromStdString(platform::GetLocalizedTypeName("amenity-atm")));
  if (info.GetMetadata(Metadata::FMD_DRIVE_THROUGH) == "yes")
    AddDetail(details, "editor/ic_drive_through_white.svg", Localized("drive_through"));
  if (auto const selfService = info.GetMetadata(Metadata::FMD_SELF_SERVICE); !selfService.empty())
    AddDetail(details, "editor/ic_self_service.svg",
              QString::fromStdString(platform::GetLocalizedTypeName("self_service-" + std::string(selfService))));
  if (info.GetMetadata(Metadata::FMD_OUTDOOR_SEATING) == "yes")
    AddDetail(details, "editor/ic_outdoor_seating.svg", Localized("outdoor_seating"));
}

// Same order as the Android place page.
QVariantList MakeDetails(place_page::Info const & info)
{
  QVariantList details;
  if (auto const population = info.GetMetadata(Metadata::FMD_POPULATION); !population.empty())
  {
    bool valid = false;
    qlonglong const count = ToQString(population).toLongLong(&valid);
    if (valid)
      AddDetail(details, "placepage/ic_groups.svg", Localized("population", {QLocale::system().toString(count)}));
  }
  AddDetail(details, "editor/ic_cuisine.svg", QString::fromStdString(info.FormatCuisines()));
  AddDetail(details, "placepage/ic_eco.svg", QString::fromStdString(info.GetOrganic()));
  AddDetail(details, "placepage/ic_second_hand.svg", QString::fromStdString(info.GetSecondHand()));
  AddDetail(details, "placepage/ic_entrance.svg", ToQString(info.GetMetadata(Metadata::FMD_FLATS)));
  if (auto const op = info.GetMetadata(Metadata::FMD_OPERATOR); !op.empty())
    AddDetail(details, "image://theme/icon-m-person", Localized("operator", {ToQString(op)}));
  if (auto const network = info.GetMetadata(Metadata::FMD_NETWORK); !network.empty())
    AddDetail(details, "placepage/ic_network_white.svg", Localized("network", {ToQString(network)}));
  AddContactDetails(details, info);
  AddAmenityDetails(details, info);
  return details;
}

// The socket icons and names of CoMaps Android; other types show their OpenStreetMap name.
QVariantMap MakeChargeSocket(ChargeSocketDescriptor const & socket)
{
  struct Known
  {
    char const * type;
    char const * icon;
    char const * name;
  };
  Known constexpr kKnown[] = {
      {"type1", "ic_charge_socket_type1.svg", "charge_socket_type1"},
      {"type1_combo", "ic_charge_socket_type1_combo.svg", "charge_socket_type1_combo"},
      {"type2", "ic_charge_socket_type2.svg", "charge_socket_type2"},
      {"type2_cable", "ic_charge_socket_type2_cable.svg", "charge_socket_type2_cable"},
      {"type2_combo", "ic_charge_socket_type2_combo.svg", "charge_socket_type2_combo"},
      {"nacs", "ic_charge_socket_nacs.svg", "charge_socket_nacs"},
      {"chademo", "ic_charge_socket_chademo.svg", "charge_socket_chademo"},
      // Type E looks like and is labeled as the domestic Schuko socket.
      {"schuko", "ic_charge_socket_schuko.svg", "charge_socket_schuko"},
      {"typee", "ic_charge_socket_schuko.svg", "charge_socket_schuko"},
  };
  QString icon = "placepage/ic_charge_socket_unknown.svg";
  QString name = ToQString(socket.type);
  for (auto const & known : kKnown)
  {
    if (socket.type == known.type)
    {
      icon = QStringLiteral("placepage/") + known.icon;
      name = Localized(known.name);
      break;
    }
  }
  // Domestic sockets have no rated power to show. The formats are Android's untranslated kw_label and count_label.
  bool const domestic = socket.type == "schuko" || socket.type == "typee";
  QString power;
  if (socket.power > 0 && !domestic)
    power = QLocale::system().toString(socket.power, 'g', 4) + QStringLiteral(" kW");
  // 0 means an unknown number of sockets.
  QString count;
  if (socket.count > 0)
    count = QStringLiteral("× ") + QString::number(socket.count);
  return {{"icon", icon}, {"type", name}, {"power", power}, {"count", count}};
}

// How long ago a yyyy-mm-dd date was, worded like CoMaps Android: "today", "3 weeks ago".
QString TimeAgo(std::string_view isoDate)
{
  QDate const date = QDate::fromString(ToQString(isoDate), QStringLiteral("yyyy-MM-dd"));
  if (!date.isValid())
    return {};
  qint64 const days = date.daysTo(QDate::currentDate());
  if (days < 0)
    return {};
  if (days == 0)
    return Localized("today").toLower();
  if (days == 1)
    return Localized("yesterday").toLower();
  if (days < 7)
    return Localized("days_ago", {QString::number(days)});
  if (days < 30)
    return Localized(days < 14 ? "week_ago" : "weeks_ago", {QString::number(days / 7)});
  if (days < 365)
    return Localized(days < 60 ? "month_ago" : "months_ago", {QString::number(days / 30)});
  return Localized(days < 730 ? "year_ago" : "years_ago", {QString::number(days / 365)});
}

// A row of the reviews page.
QVariantMap MakeReview(reviews::Review const & review)
{
  QDate const date(static_cast<int>(review.date.year()), static_cast<unsigned>(review.date.month()),
                   static_cast<unsigned>(review.date.day()));
  return {{"author", QString::fromStdString(review.author)},
          {"date", QLocale::system().toString(date, QLocale::ShortFormat)},
          {"stars", reviews::ToStarRating(review.rating)},
          {"opinion", QString::fromStdString(review.opinion)}};
}

// Like "Confirmed 3 months ago"; empty without a check date.
QString CheckedText(char const * key, std::string_view isoDate)
{
  QString const ago = TimeAgo(isoDate);
  return ago.isEmpty() ? QString() : Localized(key, {ago});
}

QString FormatTimeT(time_t t)
{
  return FormatTime(QDateTime::fromTime_t(static_cast<uint>(t)).time());
}

// Thresholds and wording follow Android.
QString ClosesDescription(time_t now, time_t nextTimeClosed)
{
  if (nextTimeClosed <= now)
    return {};
  long const minutes = (nextTimeClosed - now) / 60;
  if (minutes < 3 * 60)
    return JoinDetails({Localized("closes_in", {FormatDuration(nextTimeClosed - now)}), FormatTimeT(nextTimeClosed)});
  if (minutes < 24 * 60)
    return Localized("closes_at", {FormatTimeT(nextTimeClosed)});
  return {};
}

QString OpensDescription(time_t now, time_t nextTimeOpen)
{
  if (nextTimeOpen <= now)
    return {};
  long const minutes = (nextTimeOpen - now) / 60;
  QDateTime const opens = QDateTime::fromTime_t(static_cast<uint>(nextTimeOpen));
  if (minutes < 3 * 60)
    return JoinDetails({Localized("opens_in", {FormatDuration(nextTimeOpen - now)}), FormatTimeT(nextTimeOpen)});
  if (opens.date() == QDate::currentDate())
    return Localized("opens_at", {FormatTimeT(nextTimeOpen)});
  if (minutes < 24 * 60)
    return Localized("opens_tomorrow_at", {FormatTimeT(nextTimeOpen)});
  if (minutes < 7 * 24 * 60)
    return Localized("opens_dayoftheweek_at",
                     {QLocale::system().dayName(opens.date().dayOfWeek()), FormatTimeT(nextTimeOpen)});
  return {};
}
}  // namespace

PlacePage::PlacePage(Framework & framework, QObject * parent) : QObject(parent), m_framework(framework)
{
  m_framework.SetPlacePageListeners(
      [this]
  {
    Update();
    emit selected();
  }, [this]
  {
    m_open = false;
    if (auto * controller = ReviewController::instance()) controller->select({}, {}, {});
    emit changed();
  }, [this] { Update(); }, [this] { emit switchFullScreen(); });
  auto & manager = m_framework.GetBookmarkManager();
  manager.SetElevationActivePointChangedCallback([this] { emit elevationPointsChanged(); });
  manager.SetElevationMyPositionChangedCallback([this] { emit elevationPointsChanged(); });
  m_storageSlot = m_framework.GetStorage().Subscribe(
      [this](storage::CountryId const & id)
  {
    if (id == m_countryId)
      UpdateCountry();
  }, [this](storage::CountryId const & id, downloader::Progress const &)
  {
    if (id == m_countryId)
      UpdateCountry();
  });
}

PlacePage::~PlacePage()
{
  m_framework.GetStorage().Unsubscribe(m_storageSlot);
  m_framework.SetPlacePageListeners({}, {}, {}, {});
  auto & manager = m_framework.GetBookmarkManager();
  manager.SetElevationActivePointChangedCallback({});
  manager.SetElevationMyPositionChangedCallback({});
}

double PlacePage::elevationActivePoint() const
{
  auto const & manager = m_framework.GetBookmarkManager();
  return m_isTrack && manager.HasTrack(m_userMarkId) ? manager.GetElevationActivePoint(m_userMarkId) : -1.0;
}

double PlacePage::elevationMyPosition() const
{
  auto const & manager = m_framework.GetBookmarkManager();
  return m_isTrack && manager.HasTrack(m_userMarkId) ? manager.GetElevationMyPosition(m_userMarkId) : -1.0;
}

void PlacePage::setElevationActivePoint(double distance)
{
  auto & manager = m_framework.GetBookmarkManager();
  if (!m_isTrack || !manager.HasTrack(m_userMarkId))
    return;
  auto const elevation = manager.GetTrack(m_userMarkId)->GetElevationInfo();
  if (!elevation || elevation->GetSize() == 0)
    return;
  manager.SetElevationActivePoint(m_userMarkId, TrackPointAtDistance(*elevation, distance), distance);
}

void PlacePage::close()
{
  m_framework.DeactivateMapSelection();
}

void PlacePage::nextCoordinatesFormat()
{
  if (!m_framework.HasPlacePageInfo())
    return;
  auto const next = kCoordinatesFormats[(SavedCoordinatesFormatIndex() + 1) % kCoordinatesFormats.size()];
  settings::Set(kCoordinatesFormatSetting, static_cast<int32_t>(next));
  Update();
}

void PlacePage::toggleBookmark()
{
  if (!m_framework.HasPlacePageInfo())
    return;

  auto const & info = m_framework.GetCurrentPlacePageInfo();
  auto & manager = m_framework.GetBookmarkManager();
  auto buildInfo = info.GetBuildInfo();
  if (info.IsBookmark())
  {
    // Deleted from the bookmark list while the page was open.
    if (!IsSavedUserItem(manager, info.GetBookmarkId(), false /* isTrack */))
    {
      m_framework.DeactivateMapSelection();
      return;
    }
    manager.GetEditSession().DeleteBookmark(info.GetBookmarkId());
    buildInfo.m_match = place_page::BuildInfo::Match::FeatureOnly;
    buildInfo.m_userMarkId = kml::kInvalidMarkId;
    buildInfo.m_source = place_page::BuildInfo::Source::Other;
  }
  else
  {
    kml::BookmarkData data;
    data.m_name = info.FormatNewBookmarkName();
    data.m_point = info.GetMercator();
    data.m_color.m_predefinedColor = m_framework.LastEditedBMColor();
    if (info.IsFeature())
      SaveFeatureTypes(info.GetTypes(), data);
    auto const * bookmark =
        manager.GetEditSession().CreateBookmark(std::move(data), m_framework.LastEditedBMCategory());
    buildInfo.m_match = place_page::BuildInfo::Match::Everything;
    buildInfo.m_userMarkId = bookmark->GetId();
  }
  // Reselecting the place updates the page.
  m_framework.UpdatePlacePageInfoForCurrentSelection(buildInfo);
}

bool PlacePage::canRestoreBookmark() const
{
  return m_framework.GetBookmarkManager().HasRecentlyDeletedBookmark();
}

void PlacePage::Update()
{
  if (!m_framework.HasPlacePageInfo())
    return;

  auto const & info = m_framework.GetCurrentPlacePageInfo();
  m_open = true;
  m_title = QString::fromStdString(info.GetTitle());
  m_subtitle = QString::fromStdString(info.GetSubtitle());
  m_address = QString::fromStdString(info.GetSecondarySubtitle());
  m_secondaryTitle = QString::fromStdString(info.GetSecondaryTitle());
  m_apiBackUrl = info.GetApiUrl().empty() ? QString() : QString::fromStdString(m_framework.GetParsedBackUrl());
  m_osmDescription = QString::fromStdString(info.GetOSMDescription());
  m_isRoutePoint = info.IsRoutePoint();
  m_roadToAvoid = RoadToAvoid(info.GetRoadType());
  m_countryId = info.IsMyPosition() ? std::string() : info.GetCountryId();
  UpdateCountry();
  UpdateCoordinates(info);

  m_isBookmark = info.IsBookmark();
  m_isTrack = info.IsTrack();
  m_userMarkId = m_isTrack ? info.GetTrackId() : info.GetBookmarkId();
  m_canEdit = info.ShouldShowEditPlace();
  m_canAddPlace = info.ShouldShowAddPlace();
  m_editable = info.ShouldEnableEditPlace();
  // Tracks are shared as files and have no single point to open elsewhere.
  m_shareText.clear();
  m_geoUri.clear();
  if (!m_isTrack)
  {
    m_shareText = ShareText(info.GetLatLon(), m_framework.GetDrawScale(), info.GetTitle(), info.IsMyPosition());
    m_geoUri = QString::fromStdString(ge0::GenerateGeoUri(info.GetLatLon().m_lat, info.GetLatLon().m_lon,
                                                          m_framework.GetDrawScale(), info.GetTitle()));
  }
  UpdateOpeningHours(info.GetOpeningHours());
  m_wikiDescription = UserStyledText(info.GetWikiDescription());
  auto const wikipedia = info.GetMetadata(Metadata::FMD_WIKIPEDIA);
  m_wikiUrl = wikipedia.empty() ? QString() : QString::fromStdString(Metadata::ToWikiURL(std::string(wikipedia)));
  m_details = MakeDetails(info);
  m_chargeSockets.clear();
  for (auto const & socket : info.GetChargeSockets())
    m_chargeSockets.append(MakeChargeSocket(socket));
  m_lastChecked = CheckedText("existence_confirmed_time_ago", info.GetMetadata(Metadata::FMD_CHECK_DATE));
  m_openingHoursChecked = CheckedText("hours_confirmed_time_ago", info.GetMetadata(Metadata::FMD_CHECK_DATE_OPEN_HOURS));
  UpdateReviews(info);

  UpdateTrack();
  UpdateList();
  UpdateDistance();
  emit changed();
}

void PlacePage::UpdateCoordinates(place_page::Info const & info)
{
  m_coordinates = QString::fromStdString(info.GetFormattedCoordinate(kCoordinatesFormats[SavedCoordinatesFormatIndex()]));
  // All of them for copying; a format can be empty, e.g. UTM near the poles.
  m_coordinateValues.clear();
  for (auto const format : kCoordinatesFormats)
    if (auto const value = info.GetFormattedCoordinate(format); !value.empty())
      m_coordinateValues.append(QString::fromStdString(value));
}

void PlacePage::UpdateList()
{
  m_listName.clear();
  m_listId = kml::kInvalidMarkGroupId;
  m_color.clear();
  m_notes.clear();
  auto const & manager = m_framework.GetBookmarkManager();
  if (m_isBookmark)
  {
    auto const * bookmark = manager.GetBookmark(m_userMarkId);
    if (!bookmark)
      return;
    m_listId = bookmark->GetGroupId();
    m_listName = QString::fromStdString(manager.GetCategoryName(m_listId));
    m_color = ColorName(BookmarkColor(*bookmark));
    m_notes = UserStyledText(bookmark->GetDescription());
  }
  else if (m_isTrack)
  {
    auto const * track = manager.GetTrack(m_userMarkId);
    if (!track)
      return;
    m_listId = track->GetGroupId();
    m_listName = QString::fromStdString(manager.GetCategoryName(m_listId));
    m_color = ColorName(track->GetColor(0));
    m_notes = QString::fromStdString(kml::GetDefaultStr(track->GetData().m_description));
  }
}

void PlacePage::UpdateReviews(place_page::Info const & info)
{
  m_stars = 0.0;
  m_reviews.clear();
  auto const & featureReviews = info.GetReviews();
  if (featureReviews && !featureReviews->reviews.empty())
  {
    m_stars = reviews::ToStarRating(featureReviews->averageRating);
    for (auto const & review : featureReviews->reviews)
      m_reviews.append(MakeReview(review));
  }
  auto * controller = ReviewController::instance();
  if (!controller) return;
  QString sub;
  // Use the core's public name and geometry, never the displayed title of a bookmark.
  // MapComplete's URL resolver contacts OSM, so invoke only the local Mangrove formatter.
  if (info.IsFeature() && !info.IsMyPosition() && !info.IsBookmark() && !info.IsTrack() &&
      !info.IsRoutePoint() && !info.GetDefaultName().empty() && reviews::GetReviewEditorApp(info))
  {
    if (auto const url = reviews::internal::Mangrove::EditorUrl(info))
    {
      auto const query = QUrlQuery(QUrl(QString::fromStdString(*url)));
      auto const value = query.queryItemValue("sub", QUrl::FullyDecoded);
      if (review::parse(value).valid()) sub = value;
    }
  }
  controller->select(sub, m_title, m_reviews);
}

void PlacePage::UpdateCountry()
{
  // Outdated maps are offered for update too.
  auto country = MissingMapInfo(m_framework.GetStorage(), m_countryId, true /* withOutdated */);
  if (country != m_country)
  {
    m_country = std::move(country);
    emit countryChanged();
  }
}

void PlacePage::setList(quint64 listId)
{
  ASSERT_NOT_EQUAL(m_listId, kml::kInvalidMarkGroupId, ());
  std::vector<uint64_t> marks;
  std::vector<uint64_t> tracks;
  if (m_isTrack)
    tracks.push_back(m_userMarkId);
  else
    marks.push_back(m_userMarkId);
  // Reads the current list: the bookmark may have moved since this page was updated.
  MoveItems(m_framework.GetBookmarkManager(), marks, tracks, listId);
  m_framework.UpdatePlacePageInfoForCurrentSelection();
}

void PlacePage::setColor(int colorIndex)
{
  std::vector<uint64_t> marks;
  std::vector<uint64_t> tracks;
  if (m_isTrack)
    tracks.push_back(m_userMarkId);
  else
    marks.push_back(m_userMarkId);
  SetItemsColor(m_framework.GetBookmarkManager(), marks, tracks, colorIndex);
  m_framework.UpdatePlacePageInfoForCurrentSelection();
}

void PlacePage::UpdateMyPosition(bool hasAltitude, double altitude, double speed)
{
  if (!m_framework.HasPlacePageInfo() || !m_framework.GetCurrentPlacePageInfo().IsMyPosition())
    return;
  QStringList parts;
  if (hasAltitude)
    parts.append(FormatAltitude(altitude));
  if (speed >= 0)
    parts.append(FormatSpeed(speed));
  QString const subtitle = JoinDetails(parts);
  if (subtitle != m_subtitle)
  {
    m_subtitle = subtitle;
    emit changed();
  }
}

void PlacePage::UpdateTrack()
{
  m_trackStats.clear();
  m_elevation.clear();
  auto & manager = m_framework.GetBookmarkManager();
  auto const * track = m_isTrack ? manager.GetTrack(m_userMarkId) : nullptr;
  if (!track)
    return;

  auto const add = [this](char const * label, QString const & value)
  { m_trackStats.append(QVariantMap{{"label", Localized(label)}, {"value", value}}); };
  auto const stats = track->GetStatistics();
  add("length", QString::fromStdString(stats.GetFormattedLength()));
  if (stats.m_duration > 0)
    add("elevation_profile_time", FormatDuration(static_cast<long>(stats.m_duration)));

  auto const elevation = track->GetElevationInfo();
  if (!elevation || elevation->GetSize() == 0)
    return;
  m_elevation = ElevationChart(*elevation, stats.m_minElevation, stats.m_maxElevation);
  add("elevation_profile_ascent", QString::fromStdString(stats.GetFormattedAscent()));
  add("elevation_profile_descent", QString::fromStdString(stats.GetFormattedDescent()));
  add("elevation_profile_max_elevation", m_elevation["max"].toString());
  add("elevation_profile_min_elevation", m_elevation["min"].toString());
  char const * const difficulties[] = {nullptr, "elevation_profile_diff_level_easy",
                                       "elevation_profile_diff_level_moderate", "elevation_profile_diff_level_hard"};
  if (auto const difficulty = elevation->GetDifficulty(); difficulty > 0 && difficulty < std::size(difficulties))
    add("elevation_profile_difficulty", Localized(difficulties[difficulty]));

  // The position marker follows location updates along the track.
  manager.UpdateElevationMyPosition(m_userMarkId);
}

void PlacePage::UpdateOpeningHours(std::string_view openingHours)
{
  m_openingHours = ToQString(openingHours);
  m_openingSchedule.clear();
  m_openState = OpenUnknown;
  m_openTitle.clear();
  m_openDescription.clear();

  if (openingHours.empty())
    return;
  osmoh::OpeningHours const oh{std::string(openingHours)};
  if (!oh.IsValid())
    return;

  editor::ui::TimeTableSet tts;
  if (!oh.IsTwentyFourHours() && editor::MakeTimeTableSet(oh, tts))
    m_openingSchedule = MakeWeekSchedule(tts);

  // Local time; the feature time zone is ignored.
  time_t const now = std::time(nullptr);
  auto const info = oh.GetInfo(now);
  if (info.state == osmoh::RuleState::Unknown)
    return;

  if (oh.IsTwentyFourHours())
  {
    m_openState = Open;
    m_openTitle = Localized("twentyfour_seven");
    return;
  }

  if (info.state == osmoh::RuleState::Open)
  {
    m_openState = Open;
    m_openTitle = Localized("editor_time_open");
    m_openDescription = ClosesDescription(now, info.nextTimeClosed);
    return;
  }

  m_openState = Closed;
  m_openTitle = Localized("closed_now");
  m_openDescription = OpensDescription(now, info.nextTimeOpen);
}

void PlacePage::SetNorth(double north)
{
  m_north = north;
  if (m_open)
    UpdateDistance();
}

void PlacePage::UpdateDistance()
{
  QString distance;
  double azimuth = -1.0;
  QString bearing;
  if (m_framework.HasPlacePageInfo())
  {
    if (auto const position = m_framework.GetCurrentPosition())
    {
      // Tracks have no single point to head to.
      auto const & info = m_framework.GetCurrentPlacePageInfo();
      if (!info.IsMyPosition() && !info.IsTrack())
      {
        auto const ll = mercator::ToLatLon(*position);
        platform::Distance d;
        double azimut;
        m_framework.GetDistanceAndAzimut(info.GetMercator(), ll.m_lat, ll.m_lon, m_north, d, azimut);
        distance = QString::fromStdString(d.ToString());
        azimuth = math::RadToDeg(azimut);
        bearing = QString::number(std::lround(math::RadToDeg(ang::AngleIn2PI(azimut + m_north)))) + "°";
      }
    }
  }
  if (distance != m_distance || azimuth != m_azimuth || bearing != m_bearing)
  {
    m_distance = distance;
    m_azimuth = azimuth;
    m_bearing = bearing;
    emit distanceChanged();
  }
}
}  // namespace sailfish
