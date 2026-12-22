#include "sailfish/review_store.hpp"
#include <QLocale>
#include <QAbstractListModel>
#include <QColor>
#include <QCoreApplication>
#include <QEventLoop>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <algorithm>
#include <cassert>
#include <ctime>
#include <cmath>
#include <iostream>
#include <map>
#include <memory>
#include <vector>

struct Point { double x=0,y=0; };
namespace m2 { using PointD=Point; }
namespace review=sailfish::review;
struct ReviewController {
  review::Index values;
  static ReviewController *instance() { static ReviewController c; return &c; }
  review::Index ratings() const { return values; }
};
namespace mercator {
struct LatLon { double m_lat,m_lon; };
Point FromLatLon(double lat,double lon) { return {lat,lon}; }
LatLon ToLatLon(Point const &p) { return {p.x,p.y}; }
double DistanceOnEarth(Point const &a,Point const &b) { return std::hypot(a.x-b.x,a.y-b.y)*111000; }
}
namespace platform {
struct Distance {
  static Distance CreateFormatted(double) { return {}; }
  std::string ToString() const { return "1 km"; }
};
}
namespace osm { enum YesNoUnknown { Yes,No,Unknown }; }
namespace osmoh {
enum class RuleState { Open, Closed };
struct OpeningHours {
  std::string rules;
  explicit OpeningHours(std::string const & value) : rules(value) {}
  bool IsValid() const { return rules == "fixture"; }
  struct Info { RuleState state; };
  Info GetInfo(std::time_t stamp) const { return { stamp == 1800000000 ? RuleState::Open : RuleState::Closed }; }
};
}
namespace search {
struct Result {
  enum class Type { Feature,LatLon,PureSuggest,SuggestFromFeature,Postcode };
  Type type=Type::Feature;
  Point point;
  std::string name,address,suggestion;
  Result(Point p,std::string n):point(p),name(std::move(n)) {}
  void SetType(Type t) { type=t; }
  Type GetResultType() const { return type; }
  std::string const &GetString() const { return name; }
  std::string const &GetAddress() const { return address; }
  std::string GetLocalizedFeatureType() const { return "Place"; }
  std::string const &ReviewName() const { return name; }
  int m_mapCount=0; double m_mapStars=0;
  int m_reviewCount=0; double m_reviewStars=0;
  std::string GetFeatureDescription() const { return "Map result"; }
  bool IsSuggest() const { return type==Type::PureSuggest; }
  bool HasPoint() const { return !IsSuggest(); }
  Point GetFeatureCenter() const { return point; }
  osm::YesNoUnknown now = osm::Unknown;
  osm::YesNoUnknown IsOpenNow() const { return now; }
  std::string rules;
  std::string const & OpeningHoursRules() const { return rules; }
  double m_checkedHoursEpoch = -1;
  int GetMinutesUntilClosed() const { return 0; }
  int GetMinutesUntilOpen() const { return 0; }
  int GetHighlightRangesCount() const { return 0; }
  int GetDescHighlightRangesCount() const { return 0; }
  std::pair<uint16_t,uint16_t> const &GetHighlightRange(size_t) const { static std::pair<uint16_t,uint16_t> p;return p; }
  std::pair<uint16_t,uint16_t> const &GetDescHighlightRange(size_t) const { return GetHighlightRange(0); }
  std::string const &GetSuggestionString() const { return suggestion; }
};
struct Results {
  std::vector<Result> items;
  bool ended=false;
  size_t GetCount() const { return items.size(); }
  void AddResultNoChecks(Result &&r) { items.push_back(std::move(r)); }
  Result const &operator[](size_t i) const { return items.at(i); }
  void SetReviewScore(size_t i,double stars,int count) {
    items.at(i).m_reviewStars=stars; items.at(i).m_reviewCount=count;
  }
  auto begin() const { return items.begin(); }
  auto end() const { return items.end(); }
  bool IsEndMarker() const { return ended; }
  void Clear() { items.clear();ended=false; }
};
}
struct Bookmark {
  quint64 id,group;
  std::string name;
  Point point;
  std::string const &GetPreferredName() const { return name; }
  Point GetPivot() const { return point; }
};
struct Manager {
  std::map<quint64,Bookmark> marks;
  std::map<quint64,std::string> groups;
  std::vector<quint64> GetSortedBmGroupIdList() const {
    std::vector<quint64> result;for(auto const &g:groups)result.push_back(g.first);return result;
  }
  std::vector<quint64> GetUserMarkIds(quint64 group) const {
    std::vector<quint64> result;for(auto const &m:marks)if(m.second.group==group)result.push_back(m.first);return result;
  }
  Bookmark const *GetBookmark(quint64 id) const { auto it=marks.find(id);return it==marks.end()?nullptr:&it->second; }
  bool HasBookmark(quint64 id) const { return GetBookmark(id)!=nullptr; }
  std::string GetCategoryName(quint64 group) const { return groups.at(group); }
};
struct Framework {
  struct API { int cancelled=0;void CancelAllSearches() { ++cancelled; } } api;
  Manager manager;
  std::unique_ptr<Point> position;
  quint64 shown=0;
  int nativeSelections=0,markUpdates=0;
  search::Results mapResults;
  Manager &GetBookmarkManager() { return manager; }
  Manager const &GetBookmarkManager() const { return manager; }
  API &GetSearchAPI() { return api; }
  Point const *GetCurrentPosition() const { return position.get(); }
  void ShowBookmark(quint64 id) { shown=id; }
  void SelectSearchResult(search::Result const &,bool) { ++nativeSelections; }
  void FillSearchResultsMarks(bool,search::Results const &r) { ++markUpdates;mapResults=r; }
  void UpdateViewport(search::Results const &r) { mapResults=r; }
};
Framework GetFramework() { return {}; }

struct BookmarksNotifier : QObject
{
  static BookmarksNotifier & Instance()
  {
    static BookmarksNotifier notifier;
    return notifier;
  }

  bool notifying = false;

  void NotifyChange()
  {
    notifying = true;
    setObjectName(objectName() == "changed" ? "changed again" : "changed");
    notifying = false;
  }
};

namespace settings {
bool include=true;
void Set(char const *,bool value) { include=value; }
}
bool LoadSetting(char const *, bool) { return settings::include; }
QString Localized(QString const &key,QStringList const & = {}) { return key; }
QString FormatDuration(long) { return "1 min"; }
QString FormatLatLon(double,double) { return "Coordinates"; }

class SearchModel : public QAbstractListModel {
public:
  @PRODUCTION_ENUMS@
  Framework m_framework;
  QString m_query;
  std::string m_linkLocale;
  QTimer m_runTimer;
  bool m_filterPending = false;
  std::unique_ptr<search::Results> m_results;
  std::unique_ptr<search::Results> m_filteredResults;
  std::unique_ptr<search::Results> m_unfiltered;
  QVariantList m_savedResults;
  bool m_includeSavedPlaces=true;
  int m_minimumStars=0;
  double m_hoursEpoch=-1;
  QColor m_highlightColor;
  uint64_t m_timestamp=1;
  int preferenceSignals=0;
  int runs=0;
  bool searching=true;
  explicit SearchModel(QObject * parent = nullptr);
  void includeSavedPlacesChanged() { ++preferenceSignals; }
  void minimumStarsChanged() {}
  void hoursEpochChanged() {}
  void queryChanged() {}
  void Run()
  {
    assert(!BookmarksNotifier::Instance().notifying);
    m_runTimer.stop();
    ++runs;
    m_framework.GetSearchAPI().CancelAllSearches();
    RebuildSavedResults();
  }
  void SetSearching(bool value) { searching=value; }
  void SaveToHistory(QString const &) {}
  void setQuery(QString const &q);
  bool ApplyCurrentRatings(search::Results &, bool notify=false);
  void refreshRatings();
  void setMinimumStars(int);
  void setHoursEpoch(double);
  void Refilter();
  void RebuildFilteredResults();
  bool MatchesHours(int i) const;
  int rowCount(QModelIndex const &parent={}) const override;
  QVariant data(QModelIndex const &index,int role) const override;
  QHash<int,QByteArray> roleNames() const override;
  void RebuildSavedResults();
  void setIncludeSavedPlaces(bool);
  search::Results const &VisibleResults() const;
  search::Results MapResults() const;
  QVariantMap pointAt(int row) const;
  bool activate(int row);
  void showOnMap();
  void OnResults(uint64_t timestamp,search::Results &&results);
};

@PRODUCTION_HELPERS@
@PRODUCTION_METHODS@

int main(int argc, char ** argv) {
  QCoreApplication app(argc, argv);
  auto normal=[](QString const &s){return NormaliseSavedLabel(s);};
  auto rank=[&](QString const &a,QString const &b){return SavedLabelRank(normal(a),normal(b));};
  assert(rank("Work North","  WORK\tNorth ")==0);
  assert(rank(QString::fromUtf8("Café São João"),"cafe sao joao")==0);
  assert(rank(QString::fromUtf8("Cafe\u0301"),"cafe")==0);
  assert(rank(QString::fromUtf8("仕事 テレサ"),QString::fromUtf8("テレサ"))>=0);
  assert(rank("Work North Annex","Work North")==1);
  assert(rank("Old Work North","Work North")==2);
  assert(rank("North main work","work north")==3);
  assert(rank("Work Peter","work north")==-1);
  assert(rank("Work North","")==-1);

  SearchModel model;
  auto &manager=model.m_framework.manager;
  manager.groups={{10,"Personal"},{20,"Hidden on map"}};
  manager.marks={{1,{1,10,"Work North Annex",{1,2}}},{2,{2,10,"Work North",{3,4}}},
                 {3,{3,20,"Old Work North",{5,6}}},{4,{4,20,"North main work",{7,8}}}};
  model.m_query="work north";
  model.m_results->AddResultNoChecks(search::Result({9,10},"Native place"));
  model.RebuildSavedResults();
  assert(model.rowCount()==5);
  assert(model.data(model.index(0),SearchModel::NameRole).toString()=="Work North");
  assert(model.data(model.index(0),SearchModel::SavedPlaceRole).toBool());
  assert(model.data(model.index(4),SearchModel::NameRole).toString()=="Native place");
  assert(!model.data(model.index(4),SearchModel::SavedPlaceRole).toBool());
  assert(model.pointAt(0)["lat"].toDouble()==3 && model.pointAt(4)["lat"].toDouble()==9);
  assert(model.activate(0) && model.m_framework.shown==2 && model.m_framework.nativeSelections==0);
  assert(model.activate(4) && model.m_framework.nativeSelections==1);
  assert(model.data(model.index(0),SearchModel::DistanceRole).toString().isEmpty());
  model.showOnMap();assert(model.m_framework.mapResults.GetCount()==5);
  assert(model.m_framework.mapResults[0].GetResultType()==search::Result::Type::LatLon);
  model.setIncludeSavedPlaces(false);
  assert(!settings::include && model.rowCount()==1 && model.preferenceSignals==1);
  assert(model.pointAt(0)["lat"].toDouble()==9);
  model.setIncludeSavedPlaces(false);assert(model.preferenceSignals==1);
  model.setIncludeSavedPlaces(true);assert(settings::include && model.rowCount()==5);

  // Live updates and deleted bookmarks cannot select a different saved row.
  manager.marks.erase(2);assert(model.pointAt(0).isEmpty() && !model.activate(0));
  model.RebuildSavedResults();assert(model.rowCount()==4);
  manager.marks[1].name="Renamed";model.RebuildSavedResults();assert(model.rowCount()==3);
  model.m_hoursEpoch=0;model.RebuildSavedResults();assert(model.m_savedResults.isEmpty());
  model.m_hoursEpoch=-1;model.m_query="<b>";
  manager.marks[5]={5,10,"<b>Home & family",{0,0}};
  model.RebuildSavedResults();assert(model.rowCount()==2);
  assert(model.data(model.index(0),SearchModel::NameRole).toString()=="&lt;b&gt;Home &amp; family");
  assert(model.pointAt(0)["lat"].toDouble()==0);
  model.m_query="   ";model.RebuildSavedResults();assert(model.m_savedResults.isEmpty());
  // The local list changes immediately, before the native debounce; old callbacks are retired.
  auto const oldStamp=model.m_timestamp;
  model.setQuery("work north");assert(model.m_runTimer.isActive() && model.m_framework.api.cancelled>0);
  assert(model.m_results->GetCount()==0 && model.rowCount()==2);
  search::Results stale;stale.AddResultNoChecks(search::Result({1,1},"stale"));
  model.OnResults(oldStamp,std::move(stale));assert(model.m_results->GetCount()==0);
  search::Results fresh;fresh.AddResultNoChecks(search::Result({1,1},"fresh"));fresh.ended=true;
  model.OnResults(model.m_timestamp,std::move(fresh));assert((*model.m_results)[0].GetString()=="fresh" && !model.searching);

  // Saving with an active query must wait until the bookmark manager finishes notification.
  auto & notifier = BookmarksNotifier::Instance();
  model.m_runTimer.stop();
  manager.marks[6] = {6, 10, "Work North", {11, 12}};
  auto const cancellations = model.m_framework.api.cancelled;
  notifier.NotifyChange();
  notifier.NotifyChange();
  assert(model.m_framework.api.cancelled == cancellations && model.m_runTimer.isActive());
  QEventLoop loop;
  QObject::connect(&model.m_runTimer, &QTimer::timeout, &loop, &QEventLoop::quit);
  QTimer::singleShot(2000, &loop, &QEventLoop::quit);
  loop.exec();
  assert(model.runs == 1 && model.m_framework.api.cancelled == cancellations + 1);
  assert(model.data(model.index(0), SearchModel::NameRole).toString() == "Work North");
  assert(!model.m_runTimer.isActive());

  auto const runsBeforeClear = model.runs;
  model.setQuery("  ");
  assert(model.rowCount() == 0 && !model.m_runTimer.isActive() && !model.searching);
  assert(model.runs == runsBeforeClear);

  SearchModel rated;
  for (auto stars : {3.99, 4.0, 5.0, 0.0})
  {
    search::Result result({1,2},"Rated");
    result.now = stars == 4.0 ? osm::No : osm::Yes;
    if (stars == 4.0) result.rules = "fixture";
    result.m_reviewStars = stars;
    result.m_reviewCount = stars ? 37 : 0;
    rated.m_results->AddResultNoChecks(std::move(result));
  }
  assert(rated.data(rated.index(0),SearchModel::RatingRole).toString().contains("★ (37)"));
  assert(rated.data(rated.index(3),SearchModel::RatingRole).toString().isEmpty());
  rated.m_minimumStars = 4;
  rated.RebuildFilteredResults();
  assert(rated.rowCount()==2 && rated.MapResults().GetCount()==2);
  rated.m_hoursEpoch = 0;
  rated.RebuildFilteredResults();
  assert(rated.rowCount()==1 && rated.MapResults().GetCount()==1);
  rated.m_hoursEpoch = 1800000000000.0;
  rated.RebuildFilteredResults();
  assert(rated.rowCount()==1 && rated.MapResults().GetCount()==1);
  rated.m_hoursEpoch += 60000;
  rated.RebuildFilteredResults();
  assert(rated.rowCount()==0 && rated.MapResults().GetCount()==0);
  rated.m_hoursEpoch = -1;
  rated.m_minimumStars = 0;
  assert(rated.rowCount()==4);
  // Filtering synchronously reuses available scores before any other worker can run.
  SearchModel instant;
  instant.setQuery("Cafe");
  auto const stamp=instant.m_timestamp;
  search::Results initial;
  for (auto const & name: {"Blue", "Other", "Third"}) {
    search::Result row({-2,41},name);
    row.m_mapStars=row.name=="Blue"?3.99:4.0;
    row.m_mapCount=5;
    row.now=row.name=="Other"?osm::No:osm::Yes;
    initial.AddResultNoChecks(std::move(row));
  }
  instant.OnResults(stamp,search::Results(initial));
  instant.setMinimumStars(4);
  assert(instant.rowCount()==2 && instant.m_framework.mapResults.GetCount()==2 && !instant.runs);
  instant.setHoursEpoch(0);
  assert(instant.rowCount()==1 && instant.m_framework.mapResults.GetCount()==1);
  auto &index=ReviewController::instance()->values;
  index[review::locationKey(-2,41)]["blue"]={4.6,9};
  instant.refreshRatings();
  assert(instant.rowCount()==2 && instant.m_framework.mapResults.GetCount()==2);
  auto const active=instant.m_timestamp;
  int changes=0;
  QObject::connect(&instant,&QAbstractItemModel::dataChanged,[&] { ++changes; });
  index[review::locationKey(-2,41)]["blue"]={4.8,10};
  instant.refreshRatings();
  assert(changes==1 && instant.m_timestamp==active && !instant.runs);
  assert(instant.data(instant.index(0),SearchModel::RatingRole).toString().contains("(10)"));
  instant.OnResults(stamp,search::Results());
  assert(instant.rowCount()==2); // obsolete callback
  instant.OnResults(active,search::Results(initial));
  assert(instant.rowCount()==2); // old worker snapshot cannot overwrite a live update
  index.clear();
  instant.refreshRatings();
  assert(instant.rowCount()==1 && instant.m_framework.mapResults.GetCount()==1);
  instant.setMinimumStars(0);
  instant.setHoursEpoch(-1);
  assert(instant.rowCount()==3);
  instant.setQuery("Another");
  assert(instant.rowCount()==0 && !instant.m_unfiltered);
  SearchModel suggestions;
  notifier.NotifyChange();
  assert(!suggestions.m_runTimer.isActive());
  search::Result suggestion({0,0},"suggestion");suggestion.type=search::Result::Type::PureSuggest;suggestion.suggestion="complete";
  suggestions.m_results->AddResultNoChecks(std::move(suggestion));
  assert(suggestions.MapResults().GetCount()==0);assert(!suggestions.activate(0) && suggestions.m_query=="complete");
  std::cout<<"Saved label matching, merged row identity, stale results and deferred bookmark refresh: PASS\n";
}
