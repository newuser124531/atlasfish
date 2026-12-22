// Modified by AtlasFish contributors (2026).
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <string>
#include <string_view>
#include <vector>

class Framework;

namespace place_page
{
class Info;
}  // namespace place_page

namespace sailfish
{
// Kept free of map headers, which Qt 5.6 moc can't parse.
class PlacePage : public QObject
{
  Q_OBJECT
  Q_PROPERTY(bool open READ open NOTIFY changed)
  Q_PROPERTY(QString title READ title NOTIFY changed)
  Q_PROPERTY(QString subtitle READ subtitle NOTIFY changed)
  Q_PROPERTY(QString address READ address NOTIFY changed)
  Q_PROPERTY(QString secondaryTitle READ secondaryTitle NOTIFY changed)
  Q_PROPERTY(QString osmDescription READ osmDescription NOTIFY changed)
  Q_PROPERTY(QString notes READ notes NOTIFY changed)
  // Empty unless a bookmark or track is selected.
  Q_PROPERTY(QString listName READ listName NOTIFY changed)
  Q_PROPERTY(quint64 listId READ listId NOTIFY changed)
  Q_PROPERTY(QString color READ color NOTIFY changed)
  Q_PROPERTY(bool isRoutePoint READ isRoutePoint NOTIFY changed)
  // A Routing::Road, 0 for none or one that can't be avoided.
  Q_PROPERTY(int roadToAvoid READ roadToAvoid NOTIFY changed)
  // See MissingMapInfo().
  Q_PROPERTY(QVariantMap country READ country NOTIFY countryChanged)
  Q_PROPERTY(QString apiBackUrl READ apiBackUrl NOTIFY changed)
  Q_PROPERTY(QString distance READ distance NOTIFY distanceChanged)
  // Degrees relative to the device heading, negative without a position.
  Q_PROPERTY(double azimuth READ azimuth NOTIFY distanceChanged)
  // From true north, like "123°".
  Q_PROPERTY(QString bearing READ bearing NOTIFY distanceChanged)
  // Empty for tracks.
  Q_PROPERTY(QString shareText READ shareText NOTIFY changed)
  Q_PROPERTY(QString geoUri READ geoUri NOTIFY changed)
  Q_PROPERTY(bool isBookmark READ isBookmark NOTIFY changed)
  // The bookmark was just deleted, and saving restores it.
  Q_PROPERTY(bool canRestoreBookmark READ canRestoreBookmark NOTIFY changed)
  Q_PROPERTY(bool isTrack READ isTrack NOTIFY changed)
  Q_PROPERTY(quint64 userMarkId READ userMarkId NOTIFY changed)
  Q_PROPERTY(bool canEdit READ canEdit NOTIFY changed)
  Q_PROPERTY(bool canAddPlace READ canAddPlace NOTIFY changed)
  // Edit and add are disabled unless the map here is downloaded and editable.
  Q_PROPERTY(bool editable READ editable NOTIFY changed)
  Q_PROPERTY(QString coordinates READ coordinates NOTIFY changed)
  // Bare values of all available formats, for copying.
  Q_PROPERTY(QStringList coordinateValues READ coordinateValues NOTIFY changed)
  Q_PROPERTY(int openState READ openState NOTIFY changed)
  Q_PROPERTY(QString openTitle READ openTitle NOTIFY changed)
  Q_PROPERTY(QString openDescription READ openDescription NOTIFY changed)
  Q_PROPERTY(QString openingHours READ openingHours NOTIFY changed)
  // The week from today as {days, hours, today}; empty when it can't be shown as a table.
  Q_PROPERTY(QVariantList openingSchedule READ openingSchedule NOTIFY changed)
  Q_PROPERTY(QString wikiDescription READ wikiDescription NOTIFY changed)
  Q_PROPERTY(QString wikiUrl READ wikiUrl NOTIFY changed)
  // {label, value} rows.
  Q_PROPERTY(QVariantList trackStats READ trackStats NOTIFY changed)
  // ElevationChart() data; empty without altitudes.
  Q_PROPERTY(QVariantMap elevation READ elevation NOTIFY changed)
  // Meters along the track, negative when unset.
  Q_PROPERTY(double elevationActivePoint READ elevationActivePoint NOTIFY elevationPointsChanged)
  Q_PROPERTY(double elevationMyPosition READ elevationMyPosition NOTIFY elevationPointsChanged)
  // {icon, text, url} rows; url is opened externally when set.
  // {icon, text, url} rows; the icon is a theme image URL or a file in the icons folder.
  Q_PROPERTY(QVariantList details READ details NOTIFY changed)
  // The sockets of a charging station: {icon, type, power, count}; power and count can be empty.
  Q_PROPERTY(QVariantList chargeSockets READ chargeSockets NOTIFY changed)
  // When OpenStreetMap mappers last confirmed the place and its opening hours, like "Confirmed 3 months ago".
  Q_PROPERTY(QString lastChecked READ lastChecked NOTIFY changed)
  Q_PROPERTY(QString openingHoursChecked READ openingHoursChecked NOTIFY changed)
  // The Mangrove reviews stored in the map: the average from 1 to 5 stars, 0 without reviews, and
  // {author, date, stars, opinion} rows, newest first.
  Q_PROPERTY(double stars READ stars NOTIFY changed)
  Q_PROPERTY(QVariantList reviews READ reviews NOTIFY changed)

public:
  enum OpenState
  {
    OpenUnknown,
    Open,
    Closed
  };
  Q_ENUM(OpenState)

  explicit PlacePage(Framework & framework, QObject * parent = nullptr);
  ~PlacePage() override;

  bool open() const { return m_open; }
  QString title() const { return m_title; }
  QString subtitle() const { return m_subtitle; }
  QString address() const { return m_address; }
  QString secondaryTitle() const { return m_secondaryTitle; }
  QString osmDescription() const { return m_osmDescription; }
  QString notes() const { return m_notes; }
  QString listName() const { return m_listName; }
  quint64 listId() const { return m_listId; }
  QString color() const { return m_color; }
  bool isRoutePoint() const { return m_isRoutePoint; }
  int roadToAvoid() const { return m_roadToAvoid; }
  QVariantMap country() const { return m_country; }
  QString apiBackUrl() const { return m_apiBackUrl; }
  QString distance() const { return m_distance; }
  double azimuth() const { return m_azimuth; }
  QString bearing() const { return m_bearing; }
  QString shareText() const { return m_shareText; }
  QString geoUri() const { return m_geoUri; }
  bool isBookmark() const { return m_isBookmark; }
  bool canRestoreBookmark() const;
  bool isTrack() const { return m_isTrack; }
  quint64 userMarkId() const { return m_userMarkId; }
  bool canEdit() const { return m_canEdit; }
  bool canAddPlace() const { return m_canAddPlace; }
  bool editable() const { return m_editable; }
  QString coordinates() const { return m_coordinates; }
  QStringList coordinateValues() const { return m_coordinateValues; }
  QVariantList details() const { return m_details; }
  QVariantList chargeSockets() const { return m_chargeSockets; }
  QString lastChecked() const { return m_lastChecked; }
  QString openingHoursChecked() const { return m_openingHoursChecked; }
  double stars() const { return m_stars; }
  QVariantList reviews() const { return m_reviews; }
  int openState() const { return m_openState; }
  QString openTitle() const { return m_openTitle; }
  QString openDescription() const { return m_openDescription; }
  QString openingHours() const { return m_openingHours; }
  QVariantList openingSchedule() const { return m_openingSchedule; }
  QString wikiDescription() const { return m_wikiDescription; }
  QString wikiUrl() const { return m_wikiUrl; }
  QVariantList trackStats() const { return m_trackStats; }
  QVariantMap elevation() const { return m_elevation; }
  double elevationActivePoint() const;
  double elevationMyPosition() const;

  Q_INVOKABLE void close();
  // Cycles and persists the coordinates format.
  Q_INVOKABLE void nextCoordinatesFormat();
  // Saves the place to the last edited list, or deletes its bookmark.
  Q_INVOKABLE void toggleBookmark();
  Q_INVOKABLE void setElevationActivePoint(double distance);
  // Moves the bookmark or track to another list.
  Q_INVOKABLE void setList(quint64 listId);
  // An index into the preset colors.
  Q_INVOKABLE void setColor(int colorIndex);

  void UpdateDistance();
  // Updates the "my position" subtitle; negative speed when unknown.
  void UpdateMyPosition(bool hasAltitude, double altitude, double speed);
  // Radians from true north.
  void SetNorth(double north);

signals:
  // Also for updates in place, e.g. of my position with every fix.
  void changed();
  // Another place was selected.
  void selected();
  void distanceChanged();
  void elevationPointsChanged();
  void countryChanged();
  // A long tap on the empty map.
  void switchFullScreen();
  // An empty url when the place wasn't found.

private:
  void Update();
  void UpdateCoordinates(place_page::Info const & info);
  void UpdateOpeningHours(std::string_view openingHours);
  void UpdateTrack();
  void UpdateList();
  void UpdateCountry();
  void UpdateReviews(place_page::Info const & info);

  Framework & m_framework;
  bool m_open = false;
  QString m_title;
  QString m_subtitle;
  QString m_address;
  QString m_secondaryTitle;
  QString m_osmDescription;
  QString m_notes;
  QString m_listName;
  quint64 m_listId = 0;
  QString m_color;
  bool m_isRoutePoint = false;
  int m_roadToAvoid = 0;
  QVariantMap m_country;
  QString m_apiBackUrl;
  std::string m_countryId;
  int m_storageSlot = 0;
  QString m_distance;
  double m_azimuth = -1.0;
  QString m_bearing;
  double m_north = 0.0;
  QString m_shareText;
  QString m_geoUri;
  bool m_isBookmark = false;
  bool m_isTrack = false;
  quint64 m_userMarkId = 0;
  bool m_canEdit = false;
  bool m_canAddPlace = false;
  bool m_editable = false;
  QString m_coordinates;
  QStringList m_coordinateValues;
  QVariantList m_details;
  QVariantList m_chargeSockets;
  QString m_lastChecked;
  QString m_openingHoursChecked;
  double m_stars = 0.0;
  QVariantList m_reviews;
  int m_openState = OpenUnknown;
  QString m_openTitle;
  QString m_openDescription;
  QString m_openingHours;
  QVariantList m_openingSchedule;
  QString m_wikiDescription;
  QString m_wikiUrl;
  QVariantList m_trackStats;
  QVariantMap m_elevation;
};
}  // namespace sailfish
