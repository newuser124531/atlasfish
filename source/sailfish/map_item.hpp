// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#pragma once

// Qt 5.6's moc can't parse the C++17 in the core headers, and doesn't need them.
#ifndef Q_MOC_RUN
#include "qt/qt_common/qtoglcontextfactory.hpp"

#include "drape_frontend/gui/skin.hpp"
#include "drape_frontend/user_event_stream.hpp"

#include "platform/location_service/location_service.hpp"
#endif

#include <QQuickItem>
#include <QPointF>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <memory>
#include <optional>
#include <string>

class Framework;
class QCompass;
class QAccelerometer;
class ScreenBase;

namespace sailfish
{
class PlacePage;
class Routing;
class SailfishLocationService;
class IndoorPositioning;
class PositionMonitor;

// Hosts the drape engine inside Qt Quick. Drape renders into offscreen framebuffers in
// contexts shared through QOpenGLContext::globalShareContext(); the item shows the last
// presented frame as a scene graph texture.
class MapItem
  : public QQuickItem
  , public location::LocationObserver
{
  Q_OBJECT
  Q_PROPERTY(int myPositionMode READ myPositionMode NOTIFY myPositionModeChanged)
  Q_PROPERTY(bool onlinePositioning READ onlinePositioning WRITE setOnlinePositioning NOTIFY onlinePositioningChanged)
  // A MapMode value.
  Q_PROPERTY(int mapMode READ mapMode WRITE setMapMode NOTIFY layersChanged)
  // Bit mask of Layer values.
  Q_PROPERTY(int enabledLayers READ enabledLayers NOTIFY layersChanged)
  Q_PROPERTY(sailfish::PlacePage * placePage READ placePage CONSTANT)
  Q_PROPERTY(sailfish::Routing * routing READ routing CONSTANT)
  // Height covered by panels at the bottom; routes and searches are fitted into the map above it.
  Q_PROPERTY(
      qreal viewportBottomInset READ viewportBottomInset WRITE setViewportBottomInset NOTIFY viewportBottomInsetChanged)
  // The map width a panel covers from the left edge, in landscape, which the visible viewport leaves out too.
  Q_PROPERTY(qreal viewportLeftInset READ viewportLeftInset WRITE setViewportLeftInset NOTIFY viewportLeftInsetChanged)
  Q_PROPERTY(qreal viewportTopInset READ viewportTopInset WRITE setViewportTopInset NOTIFY viewportTopInsetChanged)
  // Width hidden by the camera cutout on each side, which the map is drawn under in landscape.
  Q_PROPERTY(qreal leftInset READ leftInset WRITE setLeftInset NOTIFY horizontalInsetsChanged)
  Q_PROPERTY(qreal rightInset READ rightInset WRITE setRightInset NOTIFY horizontalInsetsChanged)
  Q_PROPERTY(bool trackRecording READ trackRecording NOTIFY trackRecordingChanged)
  Q_PROPERTY(QString recordingSummary READ recordingSummary NOTIFY recordingStatsChanged)
  // ElevationChart() data, empty while nothing is recorded.
  Q_PROPERTY(QVariantMap recordingElevation READ recordingElevation NOTIFY recordingStatsChanged)
  // {address, coordinates, altitude, speed} for the app cover; empty without a position.
  Q_PROPERTY(QVariantMap positionInfo READ positionInfo NOTIFY positionInfoChanged)
  Q_PROPERTY(bool locationLost READ locationLost NOTIFY locationLostChanged)
  Q_PROPERTY(bool locationUnavailable READ locationUnavailable NOTIFY locationUnavailableChanged)
  Q_PROPERTY(bool transitGuiding READ transitGuiding WRITE setTransitGuiding NOTIFY transitGuidingChanged)
  Q_PROPERTY(QVariantMap transitPosition READ transitPosition NOTIFY transitPositionChanged)
  Q_PROPERTY(QVariantMap planningPosition READ planningPosition NOTIFY transitPositionChanged)
  Q_PROPERTY(QPointF searchSelectionPixel READ searchSelectionPixel NOTIFY searchSelectionPixelChanged)
  Q_PROPERTY(QPointF approximatePositionPixel READ approximatePositionPixel NOTIFY approximatePositionPixelChanged)
  Q_PROPERTY(QString approximatePositionLabel READ approximatePositionLabel NOTIFY approximatePositionLabelChanged)
  // For testing without GPS (the ?navsim search command): the position stays where the map was, and drives along
  // the route while navigating.
  Q_PROPERTY(
      bool simulatingLocation READ simulatingLocation WRITE setSimulatingLocation NOTIFY simulatingLocationChanged)
  // Taps don't select places meanwhile.
  Q_PROPERTY(bool choosingPosition READ choosingPosition NOTIFY choosingPositionChanged)
  // The region in the middle of the map while its map isn't downloaded: {countryId, name, size, status (a
  // CountriesModel::Status), progress (0..1)}; empty otherwise.
  Q_PROPERTY(QVariantMap currentCountry READ currentCountry NOTIFY currentCountryChanged)
  // The scale line and attribution stay above it.
  Q_PROPERTY(
      qreal bottomWidgetsOffset READ bottomWidgetsOffset WRITE setBottomWidgetsOffset NOTIFY bottomWidgetsOffsetChanged)
  // Height of the map controls along the top right edge; the compass stays below them.
  Q_PROPERTY(qreal topWidgetsOffset READ topWidgetsOffset WRITE setTopWidgetsOffset NOTIFY topWidgetsOffsetChanged)

public:
  // Mirrors ::MapMode without the Android-only Default mode, like the iOS mode picker.
  enum MapMode
  {
    Walking,
    Cycling,
    Driving,
    PublicTransport
  };
  Q_ENUM(MapMode)

  // The iOS layers, and the option of the public transport mode.
  enum Layer
  {
    Outdoor,
    ContourLines,
    Buildings3d,
    TransitLines
  };
  Q_ENUM(Layer)

  // Mirrors location::EMyPositionMode for QML.
  enum MyPositionMode
  {
    PendingPosition,
    NotFollowNoPosition,
    NotFollow,
    Follow,
    FollowAndRotate
  };
  Q_ENUM(MyPositionMode)

  explicit MapItem(QQuickItem * parent = nullptr);
  ~MapItem() override;

  Q_INVOKABLE void requestSailNavLocation();
  Q_INVOKABLE void retryRouteLocation();
  Q_INVOKABLE QVariantMap describeSailNavPoint(double lat, double lon) const;
  Q_INVOKABLE QVariantMap transitBoardPoint() const;
  Q_INVOKABLE void zoomIn();
  Q_INVOKABLE void zoomOut();
  Q_INVOKABLE void switchMyPositionMode();
  Q_INVOKABLE void setTransitRoutes(QVariantList const & routes);
  Q_INVOKABLE bool fitNativeRoute();
  Q_INVOKABLE bool fitTransitRoutes(QVariantList const & endpoints, int selected);
  Q_INVOKABLE void fitSelectedPlace();
  Q_INVOKABLE void markSearchSelection();
  Q_INVOKABLE bool isSearchSelection() const;
  Q_INVOKABLE void clearSearchSelection();
  QPointF searchSelectionPixel() const { return m_searchSelectionPixel; }
  QPointF approximatePositionPixel() const { return m_approximatePositionPixel; }
  QString approximatePositionLabel() const { return m_approximatePositionLabel; }
  Q_INVOKABLE QVariantMap projectTransitRoutes();
  Q_INVOKABLE void setTransitPickEnabled(bool enabled) { m_transitPickEnabled = enabled; }
  bool transitGuiding() const { return m_transitGuiding; }
  void setTransitGuiding(bool enabled);
  QVariantMap transitPosition() const { return m_transitPosition; }
  QVariantMap planningPosition() const;
  Q_INVOKABLE QVariantMap routePlanningPosition() const;
  Q_INVOKABLE QVariantMap receiverStatus() const;
  Q_INVOKABLE void attachPositioning(QObject * planner);
  bool onlinePositioning() const;
  void setOnlinePositioning(bool enabled);
  Q_INVOKABLE bool comparePositions(bool enabled);

  Q_INVOKABLE void setLayerEnabled(int layer, bool enabled);
  // Location keeps running in the background while recording.
  Q_INVOKABLE void startTrackRecording();
  // Discards the recorded track.
  Q_INVOKABLE void stopTrackRecording();
  // Saves under the default name; false when there was nothing to save.
  Q_INVOKABLE bool saveAndStopTrackRecording();
  // Empty without a position.
  Q_INVOKABLE QString myPositionShareText() const;

  // Starts at the selected place, if any. For a business the cross stays inside the selected building.
  Q_INVOKABLE void startChoosingPosition(bool business = false);
  Q_INVOKABLE void stopChoosingPosition();
  // Ends choosing and returns [lat, lon] of the cross; empty outside downloaded maps when they are required.
  Q_INVOKABLE QVariantList confirmChosenPosition(bool requireMaps = true);

  // The map in the middle is too old to edit, see MissingMapInfo(); empty otherwise.
  Q_INVOKABLE QVariantMap mapToUpdateForEditing() const;
  Q_INVOKABLE void downloadMap(QString const & countryId);
  Q_INVOKABLE void cancelMap(QString const & countryId);
  // Contour lines are on but not shown at this zoom.
  Q_INVOKABLE bool isolinesNeedZoom() const;

  int myPositionMode() const { return m_myPositionMode; }
  PlacePage * placePage() const { return m_placePage.get(); }
  Routing * routing() const { return m_routing.get(); }
  qreal viewportBottomInset() const { return m_viewportBottomInset; }
  void setViewportBottomInset(qreal inset);
  qreal viewportTopInset() const { return m_viewportTopInset; }
  void setViewportTopInset(qreal inset);
  qreal viewportLeftInset() const { return m_viewportLeftInset; }
  void setViewportLeftInset(qreal inset);
  qreal leftInset() const { return m_leftInset; }
  void setLeftInset(qreal inset);
  qreal rightInset() const { return m_rightInset; }
  void setRightInset(qreal inset);
  QString recordingSummary() const { return m_recordingSummary; }
  QVariantMap positionInfo() const { return m_positionInfo; }
  bool locationLost() const { return m_locationLost; }
  bool locationUnavailable() const { return m_locationUnavailable; }
  bool simulatingLocation() const { return m_simulationTimer.isActive(); }
  void setSimulatingLocation(bool simulating);
  QVariantMap recordingElevation() const { return m_recordingElevation; }
  bool trackRecording() const;
  bool choosingPosition() const { return m_choosingPosition; }
  qreal bottomWidgetsOffset() const { return m_bottomWidgetsOffset; }
  void setBottomWidgetsOffset(qreal offset);
  qreal topWidgetsOffset() const { return m_topWidgetsOffset; }
  void setTopWidgetsOffset(qreal offset);
  int mapMode() const;
  void setMapMode(int mode);
  int enabledLayers() const;
  QVariantMap currentCountry() const { return m_currentCountry; }

signals:
  void engineCreated();
  void myPositionModeChanged();
  void layersChanged();
  void bottomWidgetsOffsetChanged();
  void topWidgetsOffsetChanged();
  void trackRecordingChanged();
  void recordingStatsChanged();
  void positionInfoChanged();
  void onlinePositioningChanged();
  void locationLostChanged();
  void locationUnavailableChanged();
  void transitGuidingChanged();
  void transitPositionChanged();
  void transitRouteTapped(int index);
  void searchSelectionPixelChanged();
  void approximatePositionPixelChanged();
  void approximatePositionLabelChanged();
  void simulatingLocationChanged();
  void notice(QString const & message);
  // Contour lines need newer maps here.
  void isolinesNeedMaps();
  void choosingPositionChanged();
  void viewportBottomInsetChanged();
  void viewportTopInsetChanged();
  void viewportLeftInsetChanged();
  void horizontalInsetsChanged();
  void currentCountryChanged();

protected:
  QSGNode * updatePaintNode(QSGNode * oldNode, UpdatePaintNodeData *) override;
  void geometryChanged(QRectF const & newGeometry, QRectF const & oldGeometry) override;
  void touchEvent(QTouchEvent * event) override;
  void mousePressEvent(QMouseEvent * event) override;
  void mouseMoveEvent(QMouseEvent * event) override;
  void mouseReleaseEvent(QMouseEvent * event) override;
  void touchUngrabEvent() override;
  void mouseUngrabEvent() override;

private slots:
  void OnMapFramePresented();

private:
  void OnWindowChanged(QQuickWindow * window);
  void OnApplicationStateChanged(Qt::ApplicationState state);
  void CreateEngine();
  void Resize(int width, int height);
  void UpdateWidgetLayout();
  void UpdateVisibleViewport();
  void UpdateSearchSelectionPixel();
  QPointF ProjectMapPoint(m2::PointD const & mercator) const;
  void SendMouseTouch(QMouseEvent * event, df::TouchEvent::ETouchType touchType);
  // Drape needs the touches of a gesture to end it: Qt sends TouchCancel without points.
  void CancelTouch();
  void OnMyPositionModeChanged(location::EMyPositionMode mode);
  // Location runs for recording and guidance, and in the foreground while the position is on.
  void UpdateLocationService();
  bool GuidancePositionReady() const;
  void ReconnectLocation();
  void InvalidateLocation();
  void SetLocationUnavailable(bool unavailable);
  void ShowApproximateLocation(location::GpsInfo const & info, double now);
  location::GpsInfo const * ApproximateLocation() const;
  void RefreshApproximateLocation();
  void ClearApproximateLocation();
  void UpdateApproximatePositionPixel();
  void CenterOnApproximateLocation();
  void OnCompassReading();
  // Auto-downloads the map of the region the user is in.
  void OnCurrentCountryChanged(std::string const & countryId);
  // Statistics follow a running recording.
  void WatchRecording();
  void UpdatePositionInfo();
  void UpdateCurrentCountry();
  void UpdateLocation(location::GpsInfo const & info);
  // After the core has the position, which follows the fix.
  void OnUserPositionChanged(bool hasPosition);
  void SimulateLocation();
  bool PickTransitRoute(QPointF const & point);

  // location::LocationObserver
  void OnLocationError(location::TLocationError errorCode) override;
  void OnLocationUpdated(location::GpsInfo const & info) override;
  void OnMeasuredPosition(location::GpsInfo const & info, QString const & source);
  void UpdateIndoorSources();

  Framework & m_framework;
  std::unique_ptr<qt::common::QtOGLContextFactory> m_contextFactory;
  std::unique_ptr<gui::Skin> m_skin;
  std::unique_ptr<SailfishLocationService> m_locationService;
  std::unique_ptr<IndoorPositioning> m_indoor;
  std::unique_ptr<PositionMonitor> m_monitor;
  QAccelerometer * m_motion = nullptr;
  QTimer m_motionPolicy;
  std::unique_ptr<PlacePage> m_placePage;
  std::unique_ptr<Routing> m_routing;
  bool m_choosingPosition = false;
  QCompass * m_compass = nullptr;
  location::EMyPositionMode m_myPositionMode = location::PendingPosition;
  df::TouchEvent m_heldTouches;
  bool m_touchActive = false;
  double m_visualScale = 1.0;
  qreal m_bottomWidgetsOffset = 0;
  qreal m_topWidgetsOffset = 0;
  qreal m_viewportBottomInset = 0;
  qreal m_viewportTopInset = 0;
  qreal m_viewportLeftInset = 0;
  qreal m_leftInset = 0;
  qreal m_rightInset = 0;
  bool m_inBackground = false;
  QMetaObject::Connection m_windowVisibilityConnection;
  bool m_locationActive = false;
  bool m_liveLocation = false;
  bool m_preciseLocation = false;
  // The renderer can switch to its no-position mode when a fix is lost. Keep listening if location was requested.
  bool m_keepMapLocation = false;
  static constexpr int kLocationRetryMs = 60000;
  QTimer m_locationRetry;
  QTimer m_locationExpiry;
  QTimer m_locationGrace;
  QTimer m_approximateExpiry;
  int m_locationRetryDelayMs = kLocationRetryMs;
  bool m_locationUnavailable = false;
  double m_lastLocationStamp = 0;
  double m_lastProviderStamp = 0;
  bool m_locationErrorShown = false;
  bool m_locationLost = true;
  qint64 m_locateDeadlineMs = 0;
  bool m_previewCentered = false;
  bool m_transitGuiding = false;
  QVariantMap m_transitPosition;
  QVariantMap m_planningPosition;
  // Kept only in memory and separate from positions passed to the navigation engine.
  std::optional<location::GpsInfo> m_journeyEstimate;
  std::optional<location::GpsInfo> m_approximateLocation;
  std::optional<location::GpsInfo> m_coarsePreview;
  QPointF m_approximatePositionPixel{-1, -1};
  QString m_approximatePositionLabel;
  QTimer m_planningRequest;
  QVariantList m_transitRoutes;
  std::optional<m2::PointD> m_searchSelection;
  QPointF m_searchSelectionPixel{-1, -1};
  QVariantList m_transitProjection;
  std::shared_ptr<ScreenBase const> m_transitScreen;
  bool m_transitProjectionDirty = true;
  bool m_transitPickEnabled = false;
  bool m_transitTapCandidate = false;
  QPointF m_transitPress;
  bool m_hasPosition = false;
  QTimer m_simulationTimer;
  m2::PointD m_simulatedPoint;
  // The simulated route is told apart from a rebuilt one by its start and size.
  m2::PointD m_simulatedRouteStart;
  size_t m_simulatedRouteSize = 0;
  double m_simulatedDistance = 0;
  QVariantMap m_positionInfo;
  // The last fix for the cover, and when positionInfo was updated.
  bool m_hasAltitude = false;
  double m_altitude = 0;
  double m_speed = -1;
  qint64 m_positionInfoMs = 0;
  bool m_calibrationShown = false;
  QString m_recordingSummary;
  QVariantMap m_recordingElevation;
  std::string m_currentCountryId;
  QVariantMap m_currentCountry;
  QTimer m_countryProgress;
  int m_storageSlot = 0;
};
}  // namespace sailfish
