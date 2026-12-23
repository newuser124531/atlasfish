# Modified by AtlasFish contributors (2026).
# Based on CoMaps and its native Sailfish port; see docs/provenance.md.

project(atlasfish_sailfish)

option(SAILFISH_HARBOUR "Build the Jolla Harbour package with standard Sailjail permissions" OFF)
# libsailfishapp finds the data, desktop file and main QML by the executable name; Harbour requires its prefix.
if (SAILFISH_HARBOUR)
  set(APP_NAME harbour-atlasfish)
else()
  set(APP_NAME atlasfish)
endif()
include(GNUInstallDirs)
set(APP_DATA_DIR share/${APP_NAME})
if (SAILFISH_HARBOUR)
  set(VOICE_EXEC_DIR ${APP_DATA_DIR}/libexec)
else()
  set(VOICE_EXEC_DIR bin)
endif()
# The launcher's openUrl and the notification actions; Sailjail requires OrganizationName.ApplicationName.
set(DBUS_SERVICE app.atlasfish.atlasfish)
set(DBUS_PATH /app/atlasfish)

find_package(Qt5 COMPONENTS REQUIRED DBus Gui Network Qml Quick Sensors Positioning)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SAILFISHAPP REQUIRED sailfishapp)
pkg_check_modules(CMF_SECRETS REQUIRED IMPORTED_TARGET sailfishsecrets)

# The Sailfish clock format, see Is24HourClock().
pkg_check_modules(MLITE REQUIRED mlite5)
# Prompts play over PulseAudio, see PromptPlayer.
pkg_check_modules(PULSE REQUIRED libpulse-simple)

set(SRC
  app.cpp
  app_info.cpp
  app_info.hpp
  app_settings.cpp
  app_settings.hpp
  bookmark_editor.cpp
  bookmark_editor.hpp
  bookmarks_io.cpp
  bookmarks_io.hpp
  bookmarks_model.cpp
  bookmarks_model.hpp
  bundled_html.cpp
  bundled_html.hpp
  countries_model.cpp
  countries_model.hpp
  desktop_activation.hpp
  elevation.cpp
  elevation.hpp
  file_log.cpp
  file_log.hpp
  framework_access.hpp
  gnss_location_source.cpp
  gnss_location_source.hpp
  helpers.cpp
  helpers.hpp
  indoor_positioning.cpp
  indoor_positioning.hpp
  radio_observation.hpp
  position_monitor.cpp
  position_monitor.hpp
  location_policy.hpp
  location_worker.cpp
  location_worker.hpp
  map_item.cpp
  map_item.hpp
  maps_storage.cpp
  maps_storage.hpp
  offline_storage.cpp
  offline_storage.hpp
  media_pause.cpp
  media_pause.hpp
  opening_hours_editor.cpp
  opening_hours_editor.hpp
  osm_account.cpp
  osm_account.hpp
  place_editor.cpp
  place_editor.hpp
  place_page.cpp
  place_page.hpp
  prompt_player.cpp
  prompt_player.hpp
  routing.cpp
  routing.hpp
  review_api.cpp
  review_api.hpp
  review_controller.cpp
  review_controller.hpp
  review_store.cpp
  review_store.hpp
  search_model.cpp
  search_model.hpp
  url_handler.cpp
  url_handler.hpp
  voice_guide.cpp
  voice_guide.hpp
  voice_packs.cpp
  voice_packs.hpp
  world_download.cpp
  world_download.hpp
  ${OMIM_ROOT}/qt/qt_common/qtoglcontext.cpp
  ${OMIM_ROOT}/qt/qt_common/qtoglcontext.hpp
  ${OMIM_ROOT}/qt/qt_common/qtoglcontextfactory.cpp
  ${OMIM_ROOT}/qt/qt_common/qtoglcontextfactory.hpp
)

# The engine's fast-math flags may assume a fix cannot contain NaN. Qt uses NaN for missing measurements.
set_source_files_properties(map_item.cpp position_monitor.cpp indoor_positioning.cpp gnss_location_source.cpp location_worker.cpp PROPERTIES COMPILE_OPTIONS "-fno-finite-math-only")
add_library(${PROJECT_NAME}_lib SHARED ${SRC})
# No unity build for the app, so compiler errors point at one source file.
set_target_properties(${PROJECT_NAME}_lib PROPERTIES OUTPUT_NAME atlasfish AUTOMOC ON UNITY_BUILD OFF)
target_compile_options(${PROJECT_NAME}_lib PRIVATE ${OMIM_WARNING_FLAGS})
# The public AtlasFish registration is the default. Forks may supply their own UUID.
if(ATLASFISH_MANGROVE_CLIENT_ID)
  if(NOT ATLASFISH_MANGROVE_CLIENT_ID MATCHES "^[A-Fa-f0-9-]+$")
    message(FATAL_ERROR "Expected the public Mangrove client UUID")
  endif()
  target_compile_definitions(${PROJECT_NAME}_lib PRIVATE
    "ATLASFISH_MANGROVE_CLIENT_ID=\"${ATLASFISH_MANGROVE_CLIENT_ID}\"")
endif()
target_compile_definitions(${PROJECT_NAME}_lib PRIVATE "SAILFISH_APP_NAME=\"${APP_NAME}\""
                           "SAILFISH_DBUS_SERVICE=\"${DBUS_SERVICE}\"" "SAILFISH_DBUS_PATH=\"${DBUS_PATH}\""
                           "ATLASFISH_VOICE_EXEC_DIR=\"${CMAKE_INSTALL_PREFIX}/${VOICE_EXEC_DIR}\"")
# Keep the bundled 3party libraries (FreeType, ICU, ...) from interposing the system copies Qt uses.
target_link_options(${PROJECT_NAME}_lib PRIVATE -Wl,--exclude-libs,ALL)
# The bundled ICU keeps its (empty) stub data in icui18n, which comes before icuuc that needs it; GNU ld only looks
# back for symbols it already wants. The data itself is loaded from icudt75l.dat at runtime.
target_link_options(${PROJECT_NAME}_lib PRIVATE -Wl,--undefined=icudt75_dat)
target_include_directories(${PROJECT_NAME}_lib PRIVATE ${SAILFISHAPP_INCLUDE_DIRS} ${MLITE_INCLUDE_DIRS}
                           ${PULSE_INCLUDE_DIRS})
target_link_libraries(${PROJECT_NAME}_lib
  PRIVATE
    map
    location_service
    Qt5::DBus
    Qt5::Gui
    Qt5::Network
    Qt5::Qml
    Qt5::Quick
    Qt5::Sensors
    ${SAILFISHAPP_LIBRARIES}
    ${MLITE_LIBRARIES}
    ${PULSE_LIBRARIES}
)

add_executable(${PROJECT_NAME} main.cpp)
set_target_properties(${PROJECT_NAME} PROPERTIES
  OUTPUT_NAME ${APP_NAME}
  INSTALL_RPATH "${CMAKE_INSTALL_PREFIX}/${APP_DATA_DIR}/lib"
)
# The Harbour validator only accepts DT_RPATH, not the DT_RUNPATH of the new dtags.
# --export-dynamic puts main() in the dynamic symbol table for the booster, see main.cpp.
target_link_options(${PROJECT_NAME} PRIVATE -Wl,--disable-new-dtags -Wl,--export-dynamic)
target_link_libraries(${PROJECT_NAME} PRIVATE ${PROJECT_NAME}_lib)

# The data the CoMaps desktop app installs (DATA_FILES in qt/CMakeLists.txt). Most of it is generated by
# ./configure.sh, which has to run before building.
set(RUNTIME_RESOURCES
  countries-strings fonts symbols welcome.html categories.txt categories_brands.txt classificator.txt colors.txt
  copyright.html
  countries.txt countries_meta.txt editor.config packed_polygons.bin patterns.txt subtypes.csv
  transit_colors.txt types.txt mapcss-mapping.csv
)
# Not World.mwm and WorldCoasts.mwm (60 MB), like the F-Droid and web builds of CoMaps Android: WorldDownload gets
# them at the first start.
# Also the default and outdoors styles of Android, which a saved style may still name.
foreach(style walking walking_outdoor cycling cycling_outdoor driving driving_outdoor
              public-transport public-transport_outdoor default outdoors)
  list(APPEND RUNTIME_RESOURCES drules_proto_${style}_light.bin drules_proto_${style}_dark.bin)
endforeach()
list(APPEND RUNTIME_RESOURCES drules_proto_vehicle_light.bin drules_proto_vehicle_dark.bin)
# Voice phrases, the FAQ, the opening hours examples and the ICU data of the bundled ICU (the desktop app
# uses the system one), which the desktop app doesn't install.
list(APPEND RUNTIME_RESOURCES icudt75l.dat sound-strings faq.html opening_hours_how_to_edit.html)
foreach(resource ${RUNTIME_RESOURCES})
  if (IS_DIRECTORY "${OMIM_ROOT}/data/${resource}")
    install(DIRECTORY "${OMIM_ROOT}/data/${resource}" DESTINATION ${APP_DATA_DIR}/data)
  else()
    # A data file may be a link, which installs as the file it points to.
    file(REAL_PATH "${OMIM_ROOT}/data/${resource}" resource_file)
    install(FILES "${resource_file}" DESTINATION ${APP_DATA_DIR}/data RENAME ${resource})
  endif()
endforeach()

# Read at runtime by libs/platform/localization_sailfish.cpp.
install(FILES data/types_strings.txt data/strings.txt data/atlasfish_strings.txt data/voice_only_strings.txt
        DESTINATION ${APP_DATA_DIR}/data/strings)

install(TARGETS ${PROJECT_NAME} DESTINATION bin)
install(TARGETS ${PROJECT_NAME}_lib LIBRARY DESTINATION ${APP_DATA_DIR}/lib)
install(DIRECTORY sounds DESTINATION ${APP_DATA_DIR})
install(DIRECTORY qml DESTINATION ${APP_DATA_DIR} PATTERN comaps.qml EXCLUDE
        PATTERN RouteTopBar.qml EXCLUDE PATTERN ModeBar.qml EXCLUDE)
install(FILES qml/comaps.qml DESTINATION ${APP_DATA_DIR}/qml RENAME ${APP_NAME}.qml)
# SVG icons converted from the Android vector drawables, the iOS symbols and a few map symbols.
set(SVG_ICONS_DIR "${CMAKE_CURRENT_BINARY_DIR}/icons")
# The RES_DIRS of the converter.
file(GLOB ANDROID_DRAWABLES CONFIGURE_DEPENDS
  "${OMIM_ROOT}/android/*/src/main/res/drawable*/*.xml" "${OMIM_ROOT}/android/libs/*/src/main/res/drawable*/*.xml")
file(GLOB IOS_SYMBOLS CONFIGURE_DEPENDS "${OMIM_ROOT}/iphone/Maps/Images.xcassets/Interface/Symbols/*/*.svg")
add_custom_command(
  OUTPUT "${SVG_ICONS_DIR}/.stamp"
  # Starts afresh, so that icons no longer converted aren't installed.
  COMMAND ${CMAKE_COMMAND} -E remove_directory "${SVG_ICONS_DIR}"
  COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tools/android_vector_to_svg.py" "${SVG_ICONS_DIR}"
  COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tools/sf_symbol_to_svg.py" "${SVG_ICONS_DIR}"
  COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tools/map_symbol_to_svg.py" "${SVG_ICONS_DIR}"
  COMMAND ${CMAKE_COMMAND} -E touch "${SVG_ICONS_DIR}/.stamp"
  DEPENDS tools/android_vector_to_svg.py tools/sf_symbol_to_svg.py tools/map_symbol_to_svg.py ${ANDROID_DRAWABLES}
          ${IOS_SYMBOLS} ${OMIM_ROOT}/data/styles/default/light/symbols/bus-xm.svg
          ${OMIM_ROOT}/data/styles/default/light/symbols/tram-m.svg
  COMMENT "Converting Android vector drawables, iOS symbols and map symbols to SVG icons"
)
add_custom_target(${PROJECT_NAME}_icons DEPENDS "${SVG_ICONS_DIR}/.stamp")
add_dependencies(${PROJECT_NAME} ${PROJECT_NAME}_icons)
install(DIRECTORY "${SVG_ICONS_DIR}/" DESTINATION ${APP_DATA_DIR}/icons PATTERN .stamp EXCLUDE)
# The bitmaps of the CoMaps Android app, converted from WebP by tools/webp_to_png.sh, and its route point marks.
set(APP_RES ${OMIM_ROOT}/android/app/src/main/res)
set(ROUTE_POINT_ICONS ${APP_RES}/drawable/route_point_start.png ${APP_RES}/drawable/route_finish.png)
install(DIRECTORY icons/png/routing icons/png/navigation icons/png/help icons/png/placepage icons/outline
        DESTINATION ${APP_DATA_DIR}/icons)
install(FILES ${ROUTE_POINT_ICONS} DESTINATION ${APP_DATA_DIR}/icons/routing)
# The full screen direction arrow, and the Wikipedia logos traced from the iOS ones.
set(DIRECTION_ICON ${APP_RES}/drawable-sw600dp-xxhdpi/ic_direction_fullscreen.png)
install(FILES ${DIRECTION_ICON} icons/placepage/ic_wiki.svg icons/placepage/ic_wikimedia_commons.svg
        DESTINATION ${APP_DATA_DIR}/icons/placepage)
configure_file(comaps.desktop.in ${APP_NAME}.desktop @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${APP_NAME}.desktop" DESTINATION share/applications)
if (NOT SAILFISH_HARBOUR)
  # Sailjail applies it to the app by name, see the file.
  # GNUInstallDirs maps the /usr prefix to /etc.
  install(FILES comaps.profile DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/sailjail/permissions RENAME ${APP_NAME}.profile)
endif()



# AtlasFish application-owned services, independent of map generation.
find_package(ZLIB REQUIRED)
target_sources(${PROJECT_NAME}_lib PRIVATE transit_planner.cpp transit_planner.hpp regional_transit.cpp regional_transit.hpp)
target_link_libraries(${PROJECT_NAME}_lib PRIVATE ZLIB::ZLIB Qt5::Positioning PkgConfig::CMF_SECRETS)
target_include_directories(${PROJECT_NAME}_lib PRIVATE /usr/include/Sailfish)
find_package(PkgConfig REQUIRED)
pkg_check_modules(VOICE_PLAYER REQUIRED IMPORTED_TARGET libpulse-simple libresourceqt5)
add_executable(atlasfish-voice-player voice_player.cpp)
# libresourceqt5 pulls in Qt 5.6's QFutureInterface headers, which require a pre-C++20 dialect.
set_target_properties(atlasfish-voice-player PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_link_libraries(atlasfish-voice-player PRIVATE Qt5::Core PkgConfig::VOICE_PLAYER)
add_dependencies(${PROJECT_NAME} atlasfish-voice-player)
install(TARGETS atlasfish-voice-player DESTINATION ${VOICE_EXEC_DIR})
install(PROGRAMS voice_runtime/comapsfish-neural-tts DESTINATION ${VOICE_EXEC_DIR} RENAME atlasfish-neural-tts)
install(DIRECTORY voice_runtime/model/espeak-ng-data DESTINATION ${APP_DATA_DIR}/voice/model)
install(DIRECTORY voice_runtime/notices DESTINATION ${APP_DATA_DIR}/voice)
install(FILES icons/branding/atlasfish.png icons/branding/atlasfish.svg icons/branding/atlasfish-wordmark.svg icons/branding/atlasfish-wordmark.png DESTINATION ${APP_DATA_DIR}/icons/branding)
# Install our distinct icon after upstream's application icon rule.
foreach(size 86 108 128 172)
  install(FILES icons/${size}x${size}/atlasfish.png DESTINATION share/icons/hicolor/${size}x${size}/apps RENAME ${APP_NAME}.png)
endforeach()

# Voice packs: model data only, downloaded with HTTPS and unpacked in private staging.
pkg_check_modules(CMF_VOICE_ARCHIVE REQUIRED IMPORTED_TARGET libarchive)
find_package(CURL REQUIRED)
find_package(OpenSSL REQUIRED)
add_executable(atlasfish-voice-install voice_pack_install.cpp)
target_include_directories(atlasfish-voice-install PRIVATE ${OMIM_ROOT})
target_link_libraries(atlasfish-voice-install PRIVATE PkgConfig::CMF_VOICE_ARCHIVE CURL::libcurl OpenSSL::Crypto)
add_dependencies(${PROJECT_NAME} atlasfish-voice-install)
if (SAILFISH_HARBOUR)
  foreach(helper atlasfish-voice-install atlasfish-voice-player)
    set_target_properties(${helper} PROPERTIES INSTALL_RPATH "${CMAKE_INSTALL_PREFIX}/${APP_DATA_DIR}/lib")
    target_link_options(${helper} PRIVATE -Wl,--disable-new-dtags)
  endforeach()
endif()
install(TARGETS atlasfish-voice-install DESTINATION ${VOICE_EXEC_DIR})
