// Modified by AtlasFish contributors (2026).
// Based on CoMaps and its native Sailfish port; see docs/provenance.md.

#pragma once

#include "sailfish/prompt_player.hpp"

#ifndef Q_MOC_RUN
#include "geometry/point2d.hpp"
#include "sailfish/area_guidance.hpp"
#include <functional>
#endif

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <optional>
#include <string>
#include <vector>

class Framework;
struct RouteMarkData;

namespace routing
{
class FollowingInfo;
}  // namespace routing

namespace sailfish
{
class VoiceGuide;
class NeuralVoice;
class VoicePacks;

// Route planning and navigation. Kept free of map headers, which Qt 5.6 moc can't parse.
class Routing : public QObject
{
  Q_OBJECT
  Q_PROPERTY(bool active READ active NOTIFY pointsChanged)
  Q_PROPERTY(int routerType READ routerType WRITE setRouterType NOTIFY routerTypeChanged)
  Q_PROPERTY(bool modeSelected READ modeSelected NOTIFY routerTypeChanged)
  // {type, title, subtitle, isMyPosition, x, y}; type is a PointType, x and y are Mercator.
  Q_PROPERTY(QVariantList points READ points NOTIFY pointsChanged)
  Q_PROPERTY(bool building READ building NOTIFY stateChanged)
  Q_PROPERTY(QVariantList alternatives READ alternatives NOTIFY stateChanged)
  Q_PROPERTY(int selectedAlternative READ selectedAlternative NOTIFY stateChanged)
  Q_PROPERTY(bool built READ built NOTIFY stateChanged)
  Q_PROPERTY(QString summary READ summary NOTIFY stateChanged)
  Q_PROPERTY(QString arrival READ arrival NOTIFY stateChanged)
  Q_PROPERTY(QString walkingDistance READ walkingDistance NOTIFY stateChanged)
  // Transit legs as {icon, number, color, textColor}, or the distances between the points and stops of a ruler
  // route.
  Q_PROPERTY(QVariantList transitSteps READ transitSteps NOTIFY stateChanged)
  Q_PROPERTY(QVariantList drivingSteps READ drivingSteps NOTIFY stateChanged)
  Q_PROPERTY(int nextDrivingStep READ nextDrivingStep NOTIFY navigationChanged)
  Q_PROPERTY(QString errorTitle READ errorTitle NOTIFY stateChanged)
  Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY stateChanged)
  Q_PROPERTY(QStringList missingMaps READ missingMaps NOTIFY stateChanged)
  Q_PROPERTY(QString missingMapsSize READ missingMapsSize NOTIFY stateChanged)
  Q_PROPERTY(bool downloadingMissingMaps READ downloadingMissingMaps NOTIFY missingMapsProgressChanged)
  Q_PROPERTY(double missingMapsProgress READ missingMapsProgress NOTIFY missingMapsProgressChanged)
  Q_PROPERTY(QVariantMap elevation READ elevation NOTIFY stateChanged)
  Q_PROPERTY(QString ascentDescent READ ascentDescent NOTIFY stateChanged)
  // Distance of the point marked on the route, -1 without one.
  Q_PROPERTY(double elevationActivePoint READ elevationActivePoint NOTIFY elevationActivePointChanged)
  // Mask of the Road values avoided by the current router; CoMaps keeps them per vehicle.
  Q_PROPERTY(int avoidRoads READ avoidRoads NOTIFY optionsChanged)
  Q_PROPERTY(int journeyAvoidRoads READ journeyAvoidRoads NOTIFY optionsChanged)
  Q_PROPERTY(bool journeyOptimization READ journeyOptimization NOTIFY optionsChanged)
  Q_PROPERTY(bool routeOptimization READ routeOptimization WRITE setRouteOptimization NOTIFY optionsChanged)
  Q_PROPERTY(bool canReverse READ canReverse NOTIFY stateChanged)
  Q_PROPERTY(bool canStart READ canStart NOTIFY stateChanged)
  Q_PROPERTY(bool waitingForPosition READ waitingForPosition NOTIFY stateChanged)
  Q_PROPERTY(bool waitingToStart READ waitingToStart NOTIFY waitingToStartChanged)
  Q_PROPERTY(bool startIsMyPosition READ startIsMyPosition NOTIFY pointsChanged)
  Q_PROPERTY(bool disclaimerAccepted READ disclaimerAccepted NOTIFY disclaimerChanged)
  Q_PROPERTY(bool canAddStop READ canAddStop NOTIFY pointsChanged)
  // The PointType of the slot waiting for a place, -1 for none, and the index of the point to replace, -1 to add.
  Q_PROPERTY(int pickType READ pickType NOTIFY pickChanged)
  Q_PROPERTY(int pickIndex READ pickIndex NOTIFY pickChanged)
  // The route failed while roads are avoided, the likely cause.
  Q_PROPERTY(bool optionsError READ optionsError NOTIFY stateChanged)
  Q_PROPERTY(bool routeSaved READ routeSaved NOTIFY stateChanged)
  Q_PROPERTY(bool navigating READ navigating NOTIFY navigatingChanged)
  // turnIcon, distanceToTurn, street, streetParts, nextTurnIcon, hoursLeft, minutesLeft, hourUnits, minuteUnits,
  // arrival, distanceLeftValue, distanceLeftUnits, speed, speedUnits, speedLimit, speedLimitExceeded,
  // speedCamLimitExceeded, lanes as {icon, active} and progress (0..1).
  Q_PROPERTY(QVariantMap navigation READ navigation NOTIFY navigationChanged)
  // Between sunset and sunrise at the position, or by the clock (7 to 18 is day) without one.
  Q_PROPERTY(bool darkOutside READ darkOutside NOTIFY darkOutsideChanged)
  Q_PROPERTY(bool naturalVoice READ naturalVoice NOTIFY voiceChanged)
  Q_PROPERTY(QString wantedVoiceLanguage READ wantedVoiceLanguage NOTIFY voiceChanged)
  Q_PROPERTY(bool followVoiceLanguage READ followVoiceLanguage NOTIFY voiceChanged)
  Q_PROPERTY(QString selectedVoiceName READ selectedVoiceName NOTIFY voiceChanged)
  Q_PROPERTY(bool roadVoiceAvailable READ roadVoiceAvailable NOTIFY voiceChanged)
  Q_PROPERTY(QVariantList voicePacks READ voicePacks NOTIFY voicePacksChanged)
  Q_PROPERTY(bool voicePackBusy READ voicePackBusy NOTIFY voicePackTransferChanged)
  Q_PROPERTY(QString voicePackActive READ voicePackActive NOTIFY voicePackTransferChanged)
  Q_PROPERTY(double voicePackProgress READ voicePackProgress NOTIFY voicePackTransferChanged)
  Q_PROPERTY(QString voicePackStatus READ voicePackStatus NOTIFY voicePackTransferChanged)
  Q_PROPERTY(QString voicePackError READ voicePackError NOTIFY voicePackTransferChanged)
  Q_PROPERTY(bool preferNaturalVoice READ preferNaturalVoice WRITE setPreferNaturalVoice NOTIFY voiceChanged)
  Q_PROPERTY(bool voiceAvailable READ voiceAvailable NOTIFY voiceChanged)
  Q_PROPERTY(bool voiceEnabled READ voiceEnabled WRITE setVoiceEnabled NOTIFY voiceChanged)
  // A code of voiceLanguages; setting it overrides the app language.
  Q_PROPERTY(QString voiceLanguage READ voiceLanguage WRITE setVoiceLanguage NOTIFY voiceChanged)
  Q_PROPERTY(QString voiceLanguageName READ voiceLanguageName NOTIFY voiceChanged)
  // -1 without a voice.
  Q_PROPERTY(int voiceLanguageIndex READ voiceLanguageIndex NOTIFY voiceChanged)
  // {code, name, speechNote}.
  Q_PROPERTY(QVariantList voiceLanguages READ voiceLanguages NOTIFY voiceChanged)
  Q_PROPERTY(bool speechNoteInstalled READ speechNoteInstalled NOTIFY voiceChanged)
  // The chosen or the app language, even without a voice.
  Q_PROPERTY(QString wantedVoiceLanguageName READ wantedVoiceLanguageName NOTIFY voiceChanged)
  Q_PROPERTY(bool wantedHasSpeechNoteVoice READ wantedHasSpeechNoteVoice NOTIFY voiceChanged)
  Q_PROPERTY(bool announceStreets READ announceStreets WRITE setAnnounceStreets NOTIFY voiceChanged)
  // 0..100.
  Q_PROPERTY(int voiceVolume READ voiceVolume WRITE setVoiceVolume NOTIFY voiceChanged)
  // Speech Note voices as {id, name}, the first being the default with an empty id; empty without a choice. The
  // chosen voice is kept per language.
  Q_PROPERTY(QVariantList voices READ voices NOTIFY voiceChanged)
  Q_PROPERTY(QString voice READ voice WRITE setVoice NOTIFY voiceChanged)

public:
  // Mirrors routing::RouterType.
  enum RouterType
  {
    Vehicle,
    Pedestrian,
    Bicycle,
    Transit,
    Ruler
  };
  Q_ENUM(RouterType)

  // Mirrors RouteMarkType.
  enum PointType
  {
    Start,
    Intermediate,
    Finish
  };
  Q_ENUM(PointType)

  // RoutingOptions::Option values.
  enum Road
  {
    Toll = 1 << 1,
    Motorway = 1 << 2,
    Ferry = 1 << 3,
    Dirty = 1 << 4,
    Steps = 1 << 5,
    Paved = 1 << 6
  };
  Q_ENUM(Road)

#ifndef Q_MOC_RUN
  explicit Routing(Framework & framework, std::function<QVariantMap()> routeOrigin,
                   std::function<bool()> guidancePositionReady, QObject * parent = nullptr);
#endif
  ~Routing() override;

  bool active() const;
  int routerType() const;
  bool modeSelected() const { return m_modeSelected; }
  Q_INVOKABLE void setRouterType(int type);
  QVariantList points() const;
  bool building() const { return m_building; }
  QVariantList alternatives() const;
  int selectedAlternative() const { return m_selectedAlternative; }
  Q_INVOKABLE void selectAlternative(int index);
  bool built() const { return m_built; }
  QString summary() const { return m_summary; }
  QString arrival() const { return m_arrival; }
  QString walkingDistance() const { return m_walkingDistance; }
  QVariantList transitSteps() const { return m_transitSteps; }
  QVariantList drivingSteps() const { return m_drivingSteps; }
  int nextDrivingStep() const { return m_nextDrivingStep; }
  QString errorTitle() const { return m_errorTitle; }
  QString errorMessage() const { return m_errorMessage; }
  QStringList missingMaps() const { return m_missingMaps; }
  QString missingMapsSize() const;
  bool downloadingMissingMaps() const;
  // Of all the missing maps together, from 0 to 1.
  double missingMapsProgress() const;
  QVariantMap elevation() const { return m_elevation; }
  QString ascentDescent() const { return m_ascentDescent; }
  double elevationActivePoint() const { return m_elevationActivePoint; }
  int avoidRoads() const;
  int journeyAvoidRoads() const;
  bool journeyOptimization() const;
  Q_INVOKABLE void applyJourneyOptions(int mask, bool optimize);
  bool routeOptimization() const;
  void setRouteOptimization(bool enabled);
  bool canReverse() const;
  bool canStart() const;
  bool waitingForPosition() const { return m_waitingForPosition; }
  bool waitingToStart() const { return m_waitingToStart; }
  bool startIsMyPosition() const;
  bool disclaimerAccepted() const;
  bool canAddStop() const;
  bool optionsError() const { return m_optionsError; }
  int pickType() const { return m_pickType; }
  int pickIndex() const { return m_pickIndex; }
  bool routeSaved() const { return m_routeSaved; }
  // The vehicle style while navigating by car, else the style of the map mode.
  void UpdateNavigationStyle();
  bool navigating() const { return m_navigating; }
  bool drivingRecoveryPending() const { return m_resumeDriving; }
  QVariantMap navigation() const { return m_navigation; }
  bool darkOutside() const { return m_darkOutside; }

  // Called on every location update.
  void UpdateNavigation(double speedMps);
  void SuspendGuidance();
  bool RefreshAreaStart();
  // Rebuilds a route that failed for lack of a position.
  void OnPositionFound();
  void OnPlanningPositionAvailable();

  // Use the place shown in the place page.
  Q_INVOKABLE void routeFromPlace();
  Q_INVOKABLE void routeToPlace();
  Q_INVOKABLE void addStopFromPlace();
  Q_INVOKABLE void setStartToMyPosition();
  Q_INVOKABLE void cancelPendingStart() { SetWaitingToStart(false); }
  // Replaces the route with points as {lat, lon, name}, from start to finish.
  Q_INVOKABLE bool routeToSavedPlace(int type, QVariantMap const & point);
  Q_INVOKABLE void repeatGuidance();
  Q_INVOKABLE void reviewTurn(int index);
  Q_INVOKABLE void planRoute(int routerType, QVariantList const & points);
  // Snapshot of a two-point journey, using the current fix for My Position.
  Q_INVOKABLE QVariantList transitEndpoints() const;
  Q_INVOKABLE bool startTransitWalk(double lat, double lon, QString const & name);
  Q_INVOKABLE void speakTransit(QString const & text);
  Q_INVOKABLE QString voiceText(QString const & key, QStringList const & args) const;
  Q_INVOKABLE void removePoint(int index);
  // Act on the route point or road warning shown in the place page.
  Q_INVOKABLE void removePlacePoint();
  Q_INVOKABLE void avoidRoad(int road);
  Q_INVOKABLE void movePoint(int from, int to);
  // The Road mask avoided by a RouterType; 0 for the ruler, which has no options.
  Q_INVOKABLE int avoidedRoads(int routerType) const;
  // Avoiding unpaved roads allows paved ones and the other way round, as in the core.
  Q_INVOKABLE void setRoadAvoided(int routerType, int road, bool avoid);
  // Leaving the routing options, given as they were on entering: rebuilds the planned route once if they changed.
  Q_INVOKABLE void applyOptions(int previousAvoidRoads);
  Q_INVOKABLE void applyOptions(int previousAvoidRoads, bool previousRouteOptimization);
  Q_INVOKABLE void reverseRoute();
  Q_INVOKABLE void stopNavigation();
  Q_INVOKABLE void downloadMissingMaps();
  Q_INVOKABLE void cancelMissingMaps();
  Q_INVOKABLE void acceptDisclaimer();
  Q_INVOKABLE void startPick(int type, int index);
  Q_INVOKABLE void cancelPick();
  Q_INVOKABLE void pickPlace();
  Q_INVOKABLE bool pickNamedPoint(QVariantMap const & point);
  Q_INVOKABLE void pickPosition(double lat, double lon);
  Q_INVOKABLE void pickMyPosition();
  // Brings back the route saved by SaveRouteForRestart().
  Q_INVOKABLE void restoreSavedRoute();
  // Saves the built route as a track.
  Q_INVOKABLE void saveRoute();
  Q_INVOKABLE void setElevationActivePoint(double distance);
  // Also ends navigation.
  Q_INVOKABLE void close();
  // Moves the start to the position first if needed.
  Q_INVOKABLE void start();

  bool naturalVoice() const;
  QString wantedVoiceLanguage() const;
  QString selectedVoiceName() const;
  bool followVoiceLanguage() const;
  bool roadVoiceAvailable() const;
  QVariantList voicePacks() const;
  bool voicePackBusy() const;
  QString voicePackActive() const;
  double voicePackProgress() const;
  QString voicePackStatus() const;
  QString voicePackError() const;
  Q_INVOKABLE void installVoicePack(QString const & code, bool approveMissingDigest);
  Q_INVOKABLE void cancelVoicePack();
  Q_INVOKABLE void removeVoicePack(QString const & code);
  Q_INVOKABLE void useVoicePack(QString const & code);
  Q_INVOKABLE void previewVoicePack(QString const & code);
  Q_INVOKABLE QString voicePackNotices(QString const & code) const;
  bool preferNaturalVoice() const;
  void setPreferNaturalVoice(bool enabled);
  Q_INVOKABLE void cancelGuidance();
  bool voiceAvailable() const;
  bool voiceEnabled() const;
  void setVoiceEnabled(bool enabled);
  QString voiceLanguage() const;
  void setVoiceLanguage(QString const & language);
  QString voiceLanguageName() const;
  int voiceLanguageIndex() const;
  QVariantList voiceLanguages() const;
  bool speechNoteInstalled() const;
  QString wantedVoiceLanguageName() const;
  bool wantedHasSpeechNoteVoice() const;
  bool announceStreets() const;
  void setAnnounceStreets(bool announce);
  int voiceVolume() const;
  QVariantList voices() const;
  QString voice() const;
  void setVoice(QString const & voice);
  void setVoiceVolume(int volume);
  // E.g. after installing Speech Note or a voice.
  Q_INVOKABLE void refreshVoice();
  Q_INVOKABLE void openSpeechNote();
  Q_INVOKABLE void testVoice();

signals:
  void pointsChanged();
  void routerTypeChanged();
  void stateChanged();
  void waitingToStartChanged();
  void optionsChanged();
  void navigatingChanged();
  void drivingRecoveryChanged();
  // With every position while navigating.
  void navigationChanged();
  // Emitted only after the native engine reports a completed route, never for a manual stop.
  void routeArrived();
  void voiceChanged();
  void voicePacksChanged();
  void voicePackTransferChanged();
  void disclaimerChanged();
  void pickChanged();
  // New place-direction requests replace both native and online journeys.
  void routeReplacementRequested();
  // Open the missing endpoint picker once the route points are ready.
  void endpointRequested(int type);
  void message(QString const & text);
  void elevationActivePointChanged();
  void missingMapsProgressChanged();
  void darkOutsideChanged();

private:
  void AddPlacePoint(int type);
  // Also closes the place page; false without a place.
  bool TakePlacePoint(RouteMarkData & point);
  // Also makes it the default of new routes.
  void UseRouter(int type);
  // A finish without a start defaults to the current position when available.
  void AddPoint(RouteMarkData && point);
  bool EnsureDefaultStart();
  std::optional<m2::PointD> CurrentRouteOrigin() const;
  void SetWaitingToStart(bool waiting);
  bool HasJourneyOrigin() const;
  bool HasStreetPosition() const;
  void FinishAreaStart();
  void ShowPlannedNavigation();
  void UpdateAreaGuidance();
  void SpeakAreaStep(int index, bool moving);
  int AreaStep() const;
  void UpdateLiveNavigation(double speedMps);
  void PickPoint(RouteMarkData && point);
  void OnPointsChanged();
  bool ReorderWaypoints(bool reverse);
  void Build();
  void BuildCurrent(bool candidate);
  void ResetAlternatives();
  void NextAlternative();
  void CaptureAlternative();
  void FinalizeAlternatives();
  struct Alternative
  {
    int mask = 0;
    int seconds = 0;
    QVariantMap presentation;
    std::vector<m2::PointD> geometry;
  };
  void ClearResult();
  void OnRouteBuilt(int code, QStringList const & absentCountries);
  void SetRouteSummary();
  // code is a routing::RouterResultCode.
  void SetRouteError(int code, QStringList const & absentCountries);
  void SetError(QString const & title, QString const & message);
  void SaveRouteForRestart();
  void SetDrivingRecoveryPending(bool pending);
  bool ResumeDrivingAtPosition();
  void LoadDrivingSteps();
  void UpdateDrivingProgress();
  void LoadElevation();
  void ClearElevationActivePoint();
  // For the mark of the elevation chart.
  std::optional<m2::PointD> RoutePointAtDistance(double distance) const;
  void SetupRouteBuildingListener();
  void SubscribeToMapDownloads();
  void StartDarkOutsideTimer();
  void UpdateDarkOutside();
  QVariantMap MakeNavigation(routing::FollowingInfo const & info, double speedMps) const;
  void CloseRoute();
  // Closes the route without stopping the voice, e.g. to hear the arrival.
  void EndNavigation();
  // Keeps the route.
  void LeaveNavigation();
  void SetupVoice();
  void UpdateVoiceLocale();
  struct VoiceSelection
  {
    QString language;
    bool neural = false;
  };
  VoiceSelection SelectVoice(bool road) const;
  void SpeakGuidance(QStringList const & texts);
  void StopGuidance();
  std::string AppVoiceLanguage() const;
  std::string WantedVoiceLanguage() const;

  Framework & m_framework;
#ifndef Q_MOC_RUN
  std::function<QVariantMap()> m_routeOrigin;
  std::function<bool()> m_guidancePositionReady;
#endif
  // Bounded, sequential profile variants. Never offer a route which the core did not build.
  int m_journeyOptionsType = -1;
  int m_journeyOptionsMask = 0;
  std::optional<bool> m_journeyOptimize;
  QTimer m_alternativeWatchdog;
  std::vector<Alternative> m_alternatives;
  std::vector<int> m_pendingMasks;
  int m_activeMask = 0;
  int m_selectedAlternative = -1;
  int m_requestedAlternative = -1;
  enum class AlternativePhase { Idle, Base, Collecting, Selecting };
  AlternativePhase m_alternativePhase = AlternativePhase::Idle;
  bool m_building = false;
  bool m_buildCancelled = false;
  // Changes on every build and close, so that a queued result of an earlier one is dropped.
  uint32_t m_resultGeneration = 0;
  bool m_built = false;
  bool m_routeSaved = false;
  bool m_optionsError = false;
  // Explicit origins and explicit removal/reordering take precedence over the default.
  bool m_useDefaultStart = true;
  bool m_modeSelected = false;
  bool m_waitingForPosition = false;
  bool m_waitingToStart = false;
  // A broad planning origin needs replacing before a journey can open.
  // A neighbourhood origin can open it but requires alignment before following.
  bool m_needsBetterOrigin = false;
  bool m_builtFromArea = false;
  bool m_startedFromArea = false;
  bool m_aligning = false;
  int m_pickType = -1;
  int m_pickIndex = -1;
  QString m_summary;
  QString m_arrival;
  QString m_walkingDistance;
  QVariantList m_transitSteps;
  QVariantList m_drivingSteps;
  std::vector<double> m_drivingStepEnds;
  int m_nextDrivingStep = -1;
#ifndef Q_MOC_RUN
  area::Tracker m_areaTracker;
#endif
  QString m_stepLocale;
  QString m_spokenStepLocale;
  QStringList m_spokenSteps;
  QString m_errorTitle;
  QString m_errorMessage;
  QStringList m_missingMaps;
  QVariantMap m_elevation;
  QString m_ascentDescent;
  double m_elevationActivePoint = -1;
  int m_storageSlot = 0;
  bool m_navigating = false;
  bool m_resumeDriving = false;
  qint64 m_drivingRecoveryDeadline = 0;
  qint64 m_drivingSavedAt = 0;
  int m_savedNextStop = -1;
  // START moved the start to the position; navigate once the route is rebuilt.
  bool m_startWhenBuilt = false;
  QStringList m_lastGuidance;
  QVariantMap m_navigation;
  bool m_darkOutside = false;
  // Sunset needs no check on every location update.
  qint64 m_darkOutsideCheckMs = 0;
  QTimer m_darkOutsideTimer;
  VoiceGuide * m_voice = nullptr;
  NeuralVoice * m_neuralVoice = nullptr;
  VoicePacks * m_voicePacks = nullptr;
  // Speed camera beep.
  PromptPlayer m_beep;
  int m_voiceTestIndex = 0;
};
}  // namespace sailfish
