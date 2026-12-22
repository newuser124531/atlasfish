// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#include "sailfish/search_model.hpp"
#include "sailfish/review_controller.hpp"
#include "indexer/reviews_loader.hpp"
#include <QLocale>
#include <QVector>

#include "sailfish/app_settings.hpp"
#include "sailfish/bookmarks_model.hpp"
#include "sailfish/framework_access.hpp"
#include "sailfish/helpers.hpp"

#include "map/everywhere_search_params.hpp"
#include "map/bookmark_manager.hpp"
#include "map/framework.hpp"
#include "map/search_api.hpp"
#include "map/place_page_info.hpp"
#include "indexer/data_source.hpp"
#include "indexer/feature_source.hpp"
#include "indexer/feature.hpp"
#include "indexer/feature_meta.hpp"
#include "3party/opening_hours/opening_hours.hpp"
#include "map/viewport_search_params.hpp"

#include "search/displayed_categories.hpp"
#include "search/result.hpp"

#include "platform/distance.hpp"
#include "platform/settings.hpp"

#include "geometry/mercator.hpp"

#include "base/assert.hpp"

#include <QPointer>
#include <QVariantMap>
#include <QRegularExpression>
#include <QDateTime>
#include <cmath>
#include <ctime>

#include <utility>
#include <algorithm>

namespace sailfish
{
namespace
{
QString NormaliseSavedLabel(QString const & text)
{
  QString folded;
  for (auto const ch : text.normalized(QString::NormalizationForm_D).toCaseFolded())
    if (ch.category() != QChar::Mark_NonSpacing && ch.category() != QChar::Mark_SpacingCombining &&
        ch.category() != QChar::Mark_Enclosing)
      folded += ch;
  return folded.simplified();
}

// Inputs are case/accent folded and whitespace-normalised. Lower ranks come first.
int SavedLabelRank(QString const & label, QString const & query)
{
  if (query.isEmpty()) return -1;
  if (label == query) return 0;
  if (label.startsWith(query)) return 1;
  if (label.contains(query)) return 2;
  for (auto const & token : query.split(QLatin1Char(' ')))
    if (!label.contains(token)) return -1;
  return 3;
}

SearchModel::OpenState GetOpenState(search::Result const & result)
{
  switch (result.IsOpenNow())
  {
  case osm::Yes: return result.GetMinutesUntilClosed() < 60 ? SearchModel::ClosingSoon : SearchModel::Open;
  case osm::No: return result.GetMinutesUntilOpen() < 60 ? SearchModel::OpeningSoon : SearchModel::Closed;
  case osm::Unknown: return SearchModel::OpenUnknown;
  }
  return SearchModel::OpenUnknown;
}

// The highlight ranges index the code points (strings::UniString), not the UTF-16 text.
template <typename RangeFn>
QString Highlighted(std::string const & text, size_t rangesCount, RangeFn && range, QColor const & color)
{
  auto const codePoints = QString::fromStdString(text).toUcs4();
  auto const part = [&codePoints](int first, int length)
  { return QString::fromUcs4(codePoints.constData() + first, length).toHtmlEscaped(); };
  QString const open = QStringLiteral("<font color=\"%1\">").arg(color.name());
  QString styled;
  int pos = 0;
  for (size_t i = 0; i < rangesCount; ++i)
  {
    auto const & [first, length] = range(i);
    styled += part(pos, first - pos) + open + part(first, length) + QStringLiteral("</font>");
    pos = first + length;
  }
  return styled + part(pos, codePoints.size() - pos);
}
}  // namespace

SearchModel::SearchModel(QObject * parent)
  : QAbstractListModel(parent)
  , m_framework(GetFramework())
  , m_results(std::make_unique<search::Results>())
  , m_filteredResults(std::make_unique<search::Results>())
{
  m_includeSavedPlaces = LoadSetting("AtlasFishSearchSavedPlaces", true);
  m_runTimer.setSingleShot(true);
  m_runTimer.setInterval(200);
  connect(&m_runTimer, &QTimer::timeout, this, &SearchModel::Run);
  connect(&BookmarksNotifier::Instance(), &BookmarksNotifier::changed, this, [this]
  {
    // CancelAllSearches clears viewport marks through the bookmark manager.
    // Wait for the current bookmark edit to finish before restarting search.
    if (!m_query.trimmed().isEmpty())
      m_runTimer.start();
  });
}

SearchModel::~SearchModel()
{
  // Also clears the viewport search marks.
  m_framework.GetSearchAPI().CancelAllSearches();
}

int SearchModel::rowCount(QModelIndex const & parent) const
{
  return parent.isValid() ? 0 : m_savedResults.size() + static_cast<int>(VisibleResults().GetCount());
}

QVariant SearchModel::data(QModelIndex const & index, int role) const
{
  if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
    return {};

  if (index.row() < m_savedResults.size())
  {
    auto const point = m_savedResults[index.row()].toMap();
    switch (role)
    {
    case NameRole: return point["name"].toString().toHtmlEscaped();
    case DescriptionRole: return Localized("cmf_saved_place");
    case AddressRole: return point["category"].toString().toHtmlEscaped();
    case DistanceRole:
    {
      auto const position = m_framework.GetCurrentPosition();
      if (!position) return QString();
      auto const pivot = mercator::FromLatLon(point["lat"].toDouble(), point["lon"].toDouble());
      return QString::fromStdString(platform::Distance::CreateFormatted(mercator::DistanceOnEarth(*position, pivot)).ToString());
    }
    case OpenStatusRole: return QString();
    case OpenStateRole: return OpenUnknown;
    case SuggestRole: return false;
    case RatingRole: return QString();
    case SavedPlaceRole: return true;
    default: return {};
    }
  }
  auto const & result = VisibleResults()[static_cast<size_t>(index.row() - m_savedResults.size())];
  bool const isFeature = result.GetResultType() == search::Result::Type::Feature;
  switch (role)
  {
  case NameRole:
    // Unnamed places are titled by their type.
    if (result.GetString().empty() && isFeature)
      return QString::fromStdString(result.GetLocalizedFeatureType()).toHtmlEscaped();
    return Highlighted(result.GetString(), result.GetHighlightRangesCount(),
                       [&](size_t i) { return result.GetHighlightRange(i); }, m_highlightColor);
  case DescriptionRole:
    return isFeature ? QString::fromStdString(result.GetFeatureDescription()) : QString();
  case AddressRole:
    return Highlighted(result.GetAddress(), result.GetDescHighlightRangesCount(),
                       [&](size_t i) { return result.GetDescHighlightRange(i); }, m_highlightColor);
  case DistanceRole:
  {
    auto const position = m_framework.GetCurrentPosition();
    if (!position || !result.HasPoint() || result.IsSuggest())
      return QString();
    return QString::fromStdString(
        platform::Distance::CreateFormatted(mercator::DistanceOnEarth(*position, result.GetFeatureCenter()))
            .ToString());
  }
  case OpenStatusRole:
    if (m_hoursEpoch > 0 && isFeature) return QStringLiteral("Open at selected time");
    switch (GetOpenState(result))
    {
    case Open: return Localized("editor_time_open");
    case ClosingSoon: return Localized("closes_in", {FormatDuration(result.GetMinutesUntilClosed() * 60L)});
    case OpeningSoon: return Localized("opens_in", {FormatDuration(result.GetMinutesUntilOpen() * 60L)});
    case Closed: return Localized("closed");
    case OpenUnknown: return QString();
    }
    return QString();
  case OpenStateRole: return m_hoursEpoch > 0 && isFeature ? Open : GetOpenState(result);
  case SuggestRole: return result.IsSuggest();
  case RatingRole:
    if (!isFeature || result.m_reviewStars <= 0 || !result.m_reviewCount) return QString();
    return QLocale().toString(result.m_reviewStars, 'f', 1) + " ★ (" + QString::number(result.m_reviewCount) + ")";
  case SavedPlaceRole: return false;
  default: return {};
  }
}

QHash<int, QByteArray> SearchModel::roleNames() const
{
  return {{NameRole, "name"},         {DescriptionRole, "description"}, {AddressRole, "address"},
          {DistanceRole, "distance"}, {OpenStatusRole, "openStatus"},   {OpenStateRole, "openState"},
          {SuggestRole, "suggest"}, {SavedPlaceRole, "savedPlace"}, {RatingRole, "ratingLabel"}};
}

void SearchModel::setQuery(QString const & query)
{
  if (query == m_query)
    return;
  m_query = query;
  m_filterPending = false;
  m_runTimer.setInterval(200);
  bool const hasQuery = !m_query.trimmed().isEmpty();
  if (!hasQuery && m_minimumStars)
  {
    m_minimumStars = 0;
    emit minimumStarsChanged();
  }
  if (!hasQuery && m_hoursEpoch >= 0)
  {
    m_hoursEpoch = -1;
    emit hoursEpochChanged();
  }
  m_linkLocale.clear();
  // Retire the previous query before the debounce so its rows cannot be selected or restored.
  ++m_timestamp;
  m_framework.GetSearchAPI().CancelAllSearches();
  beginResetModel();
  m_unfiltered.reset();
  m_results->Clear();
  m_filteredResults->Clear();
  RebuildSavedResults();
  endResetModel();
  SetSearching(hasQuery);
  emit queryChanged();
  if (hasQuery)
    m_runTimer.start();
  else
    m_runTimer.stop();
}

QVariantList SearchModel::categories() const
{
  QVariantList categories;
  auto const & displayed = m_framework.GetDisplayedCategories();
  auto const locale = GetInputLocale();
  for (auto const & key : displayed.GetKeys())
  {
    // The first synonym in the search language is the category name, with English as a fallback.
    std::string name, english;
    displayed.ForEachSynonym(key, [&](std::string const & synonym, std::string const & synonymLocale)
    {
      if (name.empty() && synonymLocale == locale)
        name = synonym;
      if (english.empty() && synonymLocale == "en")
        english = synonym;
    });
    if (key == "category_eat")
    {
      categories.append(QVariantMap{{"key", "cmf_restaurant"}, {"name", "Restaurant"}});
      categories.append(QVariantMap{{"key", "cmf_cafe"}, {"name", "Café"}});
      categories.append(QVariantMap{{"key", "cmf_bar"}, {"name", "Bar"}});
      categories.append(QVariantMap{{"key", "cmf_pub"}, {"name", "Pub"}});
      continue;
    }
    QVariantMap category;
    category["key"] = QString::fromStdString(key);
    category["name"] = QString::fromStdString(name.empty() ? english : name);
    categories.append(category);
  }
  return categories;
}

void SearchModel::searchCategory(QString const & name, bool addToHistory)
{
  // The trailing space tells the search that the category name is complete.
  m_categoryQuery = name + ' ';
  setQuery(m_categoryQuery);
  if (addToHistory)
    SaveToHistory(name);
}

void SearchModel::searchFromLink(QString const & query, QString const & locale)
{
  setQuery(query);
  m_linkLocale = locale.toStdString();
}

bool SearchModel::activate(int row)
{
  if (row < 0 || row >= rowCount()) return false;
  if (row < m_savedResults.size())
  {
    auto const id = m_savedResults[row].toMap()["id"].toULongLong();
    if (!m_framework.GetBookmarkManager().HasBookmark(id)) return false;
    ++m_timestamp;
    m_runTimer.stop();
    m_framework.GetSearchAPI().CancelAllSearches();
    SetSearching(false);
    SaveToHistory(m_query);
    m_framework.ShowBookmark(id);
    return true;
  }
  auto const & result = VisibleResults()[static_cast<size_t>(row - m_savedResults.size())];
  if (result.IsSuggest())
  {
    setQuery(QString::fromStdString(result.GetSuggestionString()));
    return false;
  }
  SaveToHistory(m_query);
  m_framework.SelectSearchResult(result, true /* animation */);
  return true;
}

void SearchModel::showOnMap()
{
  if (rowCount() == 0) return;
  SaveToHistory(m_query);
  auto const results = MapResults();
  m_framework.FillSearchResultsMarks(true, results);
  m_framework.UpdateViewport(results);
}

QString SearchModel::ukPostcode(QString const & text) const
{
  QString compact = text.trimmed().toUpper();
  compact.remove(QRegularExpression(QStringLiteral("\\s+")));
  // Accept syntactically complete postcodes only for network lookup; no address or partial code is sent.
  static QRegularExpression const full(QStringLiteral("^(?:GIR0AA|[A-Z]{1,2}[0-9][0-9A-Z]?[0-9][A-Z]{2})$"));
  if (!full.match(compact).hasMatch()) return {};
  compact.insert(compact.size() - 3, QLatin1Char(' '));
  return compact;
}

QVariantMap SearchModel::pointAt(int row) const
{
  if (row < 0 || row >= rowCount()) return {};
  if (row < m_savedResults.size())
  {
    auto const id = m_savedResults[row].toMap()["id"].toULongLong();
    auto const * bookmark = m_framework.GetBookmarkManager().GetBookmark(id);
    if (!bookmark) return {};
    auto const point = mercator::ToLatLon(bookmark->GetPivot());
    return {{"lat", point.m_lat}, {"lon", point.m_lon},
            {"name", QString::fromStdString(bookmark->GetPreferredName()).left(240)}};
  }
  auto const & result = VisibleResults()[static_cast<size_t>(row - m_savedResults.size())];
  if (result.IsSuggest() || !result.HasPoint()) return {};
  auto const point = mercator::ToLatLon(result.GetFeatureCenter());
  auto name = QString::fromStdString(result.GetString());
  if (name.isEmpty()) name = QString::fromStdString(result.GetAddress());
  if (name.isEmpty() && result.GetResultType() == search::Result::Type::Feature)
    name = QString::fromStdString(result.GetLocalizedFeatureType());
  if (name.isEmpty()) name = FormatLatLon(point.m_lat, point.m_lon);
  return {{"lat", point.m_lat}, {"lon", point.m_lon}, {"name", name.left(240)}};
}

bool SearchModel::selectPostcode(QVariantMap const & point)
{
  auto const code = ukPostcode(point.value("name").toString());
  bool latOk = false, lonOk = false;
  double const lat = point.value("lat").toDouble(&latOk), lon = point.value("lon").toDouble(&lonOk);
  if (code.isEmpty() || !latOk || !lonOk || !std::isfinite(lat) || !std::isfinite(lon) || lat < 49 || lat > 61 || lon < -9 || lon > 3) return false;
  m_framework.GetSearchAPI().CancelAllSearches();
  m_framework.StopLocationFollow();
  place_page::BuildInfo info;
  info.m_source = place_page::BuildInfo::Source::Search;
  info.m_match = place_page::BuildInfo::Match::Nothing;
  info.m_mercator = mercator::FromLatLon(lat, lon);
  info.m_postcode = code.toStdString();
  info.m_needAnimationOnSelection = false;
  m_framework.SetViewportCenter(info.m_mercator, 16);
  m_framework.BuildAndSetPlacePageInfo(info);
  SaveToHistory(code);
  return true;
}

search::Results const & SearchModel::VisibleResults() const
{
  return m_hoursEpoch >= 0 || m_minimumStars ? *m_filteredResults : *m_results;
}

void SearchModel::setIncludeSavedPlaces(bool include)
{
  if (include == m_includeSavedPlaces) return;
  m_includeSavedPlaces = include;
  settings::Set("AtlasFishSearchSavedPlaces", include);
  beginResetModel();
  RebuildSavedResults();
  endResetModel();
  emit includeSavedPlacesChanged();
  if (!m_query.isEmpty()) m_framework.FillSearchResultsMarks(true, MapResults());
}

void SearchModel::RebuildSavedResults()
{
  m_savedResults.clear();
  // Saved labels carry no verified opening hours. Keep the existing hours filter honest.
  if (!m_includeSavedPlaces || m_hoursEpoch >= 0 || m_minimumStars) return;
  auto const query = NormaliseSavedLabel(m_query);
  if (query.isEmpty()) return;
  auto const & manager = m_framework.GetBookmarkManager();
  for (auto const category : manager.GetSortedBmGroupIdList())
    for (auto const id : manager.GetUserMarkIds(category))
    {
      auto const * bookmark = manager.GetBookmark(id);
      if (!bookmark) continue;
      auto const name = QString::fromStdString(bookmark->GetPreferredName());
      int const rank = SavedLabelRank(NormaliseSavedLabel(name), query);
      if (rank < 0) continue;
      auto const point = mercator::ToLatLon(bookmark->GetPivot());
      m_savedResults.append(QVariantMap{{"id", QVariant::fromValue<quint64>(id)}, {"name", name},
          {"lat", point.m_lat}, {"lon", point.m_lon}, {"rank", rank},
          {"category", QString::fromStdString(manager.GetCategoryName(category))}});
    }
  std::sort(m_savedResults.begin(), m_savedResults.end(), [](QVariant const & left, QVariant const & right)
  {
    auto const a = left.toMap(), b = right.toMap();
    if (a["rank"].toInt() != b["rank"].toInt()) return a["rank"].toInt() < b["rank"].toInt();
    int const names = QString::localeAwareCompare(a["name"].toString(), b["name"].toString());
    return names != 0 ? names < 0 : a["id"].toULongLong() < b["id"].toULongLong();
  });
}

search::Results SearchModel::MapResults() const
{
  search::Results results;
  for (auto const & item : m_savedResults)
  {
    auto const point = item.toMap();
    search::Result result(mercator::FromLatLon(point["lat"].toDouble(), point["lon"].toDouble()),
                          point["name"].toString().toStdString());
    result.SetType(search::Result::Type::LatLon);
    results.AddResultNoChecks(std::move(result));
  }
  for (auto const & result : VisibleResults())
    if (!result.IsSuggest() && result.HasPoint()) results.AddResultNoChecks(search::Result(result));
  return results;
}

static quint64 RatingLocation(m2::PointD const & center)
{
  auto const point = mercator::ToLatLon(center);
  return review::locationKey(point.m_lat, point.m_lon);
}

static review::Summary Score(search::Result const & result, review::Index const & ratings)
{
  if (!ratings.isEmpty())
  {
    auto const place = ratings.constFind(RatingLocation(result.GetFeatureCenter()));
    if (place != ratings.constEnd())
    {
      auto const match = place->constFind(review::textKey(QString::fromStdString(result.ReviewName())));
      if (match != place->constEnd()) return *match; // A live snapshot may contain zero reviews.
    }
  }
  return {result.m_mapStars, result.m_mapCount};
}

// Reconcile late worker batches with the latest snapshot without reading the map on the GUI thread.
bool SearchModel::ApplyCurrentRatings(search::Results & results, bool notify)
{
  auto * controller = ReviewController::instance();
  if (!controller) return false;
  bool membershipChanged = false;
  auto const ratings = controller->ratings();
  for (size_t i = 0; i < results.GetCount(); ++i)
  {
    auto const & result = results[i];
    if (result.GetResultType() != search::Result::Type::Feature) continue;
    auto const score = Score(result, ratings);
    if (score.stars == result.m_reviewStars && score.count == result.m_reviewCount) continue;
    if (review::accepts(score.stars, m_minimumStars) != review::accepts(result.m_reviewStars, m_minimumStars))
      membershipChanged = true;
    results.SetReviewScore(i, score.stars, score.count);
    if (notify)
    {
      auto const item = index(m_savedResults.size() + static_cast<int>(i), 0);
      emit dataChanged(item, item, {RatingRole});
    }
  }
  return membershipChanged;
}

void SearchModel::refreshRatings()
{
  if (m_query.trimmed().isEmpty()) return;
  if (m_unfiltered) ApplyCurrentRatings(*m_unfiltered);
  bool const filtered = m_minimumStars || m_hoursEpoch >= 0;
  if (ApplyCurrentRatings(*m_results, !filtered))
  {
    beginResetModel();
    RebuildFilteredResults();
    endResetModel();
    m_framework.FillSearchResultsMarks(true, MapResults());
  }
  else if (filtered)
    ApplyCurrentRatings(*m_filteredResults, true);
}

void SearchModel::Refilter()
{
  // Reuse the current list immediately. A fresh ranked search can then find
  // additional qualifying places beyond the original native result limit.
  ++m_timestamp;
  m_framework.GetSearchAPI().CancelAllSearches();
  beginResetModel();
  if (m_hoursEpoch < 0 && !m_minimumStars && m_unfiltered) *m_results = *m_unfiltered;
  RebuildFilteredResults();
  RebuildSavedResults();
  endResetModel();
  m_framework.FillSearchResultsMarks(true, MapResults());
  if (!m_query.trimmed().isEmpty())
  {
    SetSearching(true);
    m_filterPending = true;
    m_runTimer.start(75);
  }
}

void SearchModel::setMinimumStars(int minimum)
{
  if (minimum == m_minimumStars || minimum < 0 || minimum == 1 || minimum > 5) return;
  m_minimumStars = minimum;
  Refilter();
  emit minimumStarsChanged();
}

void SearchModel::setHoursEpoch(double epoch)
{
  if (!std::isfinite(epoch) || (epoch > 0 && (epoch < 946684800000.0 || epoch > 4102444800000.0))) return;
  if (epoch < 0) epoch = -1;
  if (m_hoursEpoch == epoch) return;
  m_hoursEpoch = epoch;
  Refilter();
  emit hoursEpochChanged();
}

// Reuse the rules already read by CoMaps. Evaluating them on the search worker
// rejects closed places before the result limit, even with a star filter active.
static bool OpenAt(search::Result const & result, double epoch)
{
  if (epoch < 0 || result.IsSuggest()) return true;
  if (result.GetResultType() != search::Result::Type::Feature) return false;
  if (epoch == 0) return result.IsOpenNow() == osm::Yes;
  auto const & rules = result.OpeningHoursRules();
  if (rules.empty()) return false;
  osmoh::OpeningHours const hours(rules);
  return hours.IsValid() && hours.GetInfo(static_cast<std::time_t>(epoch / 1000.0)).state == osmoh::RuleState::Open;
}

bool SearchModel::MatchesHours(int rawRow) const
{
  auto const & result = (*m_results)[static_cast<size_t>(rawRow)];
  return result.m_checkedHoursEpoch == m_hoursEpoch || OpenAt(result, m_hoursEpoch);
}

void SearchModel::RebuildFilteredResults()
{
  m_filteredResults->Clear();
  if (m_hoursEpoch < 0 && !m_minimumStars) return;
  for (int i = 0; i < static_cast<int>(m_results->GetCount()); ++i)
  {
    auto const & result = (*m_results)[static_cast<size_t>(i)];
    if (m_minimumStars && result.m_reviewStars < m_minimumStars) continue;
    if (m_hoursEpoch < 0 || MatchesHours(i)) m_filteredResults->AddResultNoChecks(search::Result(result));
  }
}

QStringList SearchModel::history() const
{
  QStringList history;
  for (auto const & request : m_framework.GetSearchAPI().GetLastSearchQueries())
    history.append(QString::fromStdString(request.second));
  return history;
}

void SearchModel::clearHistory()
{
  m_framework.GetSearchAPI().ClearSearchHistory();
  emit historyChanged();
}

void SearchModel::SaveToHistory(QString const & query)
{
  QString const trimmed = query.trimmed();
  if (trimmed.isEmpty() || !AppSettings::IsSearchHistoryEnabled())
    return;
  m_framework.GetSearchAPI().SaveSearchQuery({GetInputLocale(), trimmed.toStdString()});
  emit historyChanged();
}

void SearchModel::Run()
{
  m_runTimer.stop();
  auto const timestamp = ++m_timestamp;
  auto & api = m_framework.GetSearchAPI();
  // Refilter already retired the old worker and replaced the visible marks.
  if (!m_filterPending)
  {
    api.CancelAllSearches();
    beginResetModel();
    RebuildSavedResults();
    endResetModel();
    if (m_minimumStars || m_hoursEpoch >= 0)
      m_framework.FillSearchResultsMarks(true, MapResults());
  }
  m_filterPending = false;
  m_runTimer.setInterval(200);
  if (m_query.trimmed().isEmpty())
  {
    SetSearching(false);
    return;
  }

  bool const isCategory = m_query == m_categoryQuery;
  // The keyboard may have changed since the last search.
  auto const locale = m_linkLocale.empty() ? GetInputLocale() : m_linkLocale;
  auto const code = isCategory ? QString() : ukPostcode(m_query);
  auto const effectiveQuery = code.isEmpty() ? m_query : code;
  // The viewport engine has no custom-hours parameter. While filtered, display only the filtered everywhere results.
  if (m_hoursEpoch < 0 && !m_minimumStars)
    api.SearchInViewport({effectiveQuery.toStdString(), locale, {} /* timeout */, isCategory, {} /* onStarted */, {} /* onCompleted */});

  // Results arrive on the GUI thread and may outlive the page that owns the model.
  QPointer<SearchModel> self(this);
  search::EverywhereSearchParams params{effectiveQuery.toStdString(),
                                        locale,
                                        {} /* timeout */,
                                        isCategory,
                                        // The product infos aren't shown.
                                        [self, timestamp](search::Results results, std::vector<search::ProductInfo>)
  {
    if (self)
      self->OnResults(timestamp, std::move(results));
  }};
  // The worker gets a value snapshot. It never calls a UI object or a network service.
  auto * controller = ReviewController::instance();
  auto const ratings = controller ? controller->ratings() : review::Index();
  if (!m_reviewLoader) m_reviewLoader = std::make_shared<reviews::Loader>(m_framework.GetDataSource());
  if (m_minimumStars)
    params.m_hasCachedRating = [ratings](m2::PointD const & center) {
      return !ratings.isEmpty() && ratings.contains(RatingLocation(center));
    };
  params.m_acceptResult = [ratings, loader = m_reviewLoader, minimum = m_minimumStars,
                           hours = m_hoursEpoch](search::Result & result) {
    if (result.GetResultType() == search::Result::Type::Feature)
    {
      if (result.ReviewRating() >= 0)
      {
        auto const stats = loader->GetRatingStats(result.GetFeatureID());
        result.m_mapCount = static_cast<int>(stats.count);
        result.m_mapStars = stats.Stars();
      }
      auto const score = Score(result, ratings);
      result.m_reviewStars = score.stars;
      result.m_reviewCount = score.count;
    }
    if (!review::accepts(result.m_reviewStars, minimum) || !OpenAt(result, hours)) return false;
    result.m_checkedHoursEpoch = hours;
    return true;
  };
  SetSearching(api.SearchEverywhere(std::move(params)));
}

void SearchModel::OnResults(uint64_t timestamp, search::Results && results)
{
  if (timestamp != m_timestamp)
    return;

  if (!results.IsEndMarker() && results.GetCount() < VisibleResults().GetCount()) return;
  ApplyCurrentRatings(results);
  if (m_hoursEpoch < 0 && !m_minimumStars)
    m_unfiltered = std::make_unique<search::Results>(results);
  beginResetModel();
  *m_results = std::move(results);
  RebuildFilteredResults();
  endResetModel();
  if (m_minimumStars || m_hoursEpoch >= 0 || !m_savedResults.isEmpty()) m_framework.FillSearchResultsMarks(true, MapResults());
  if (m_results->IsEndMarker())
    SetSearching(false);
}

void SearchModel::SetSearching(bool searching)
{
  if (searching == m_searching)
    return;
  m_searching = searching;
  emit searchingChanged();
}
}  // namespace sailfish
