# Loaded at the end of project(atlasfish_sailfish), after 3party is configured.
# Expat's entropy sources set feature-test macros before their system headers.
# A unity translation unit can include those headers earlier through xmlparse.c,
# hiding O_CLOEXEC and declarations of arc4random, arc4random_buf and getentropy.
if(NOT TARGET expat)
  message(FATAL_ERROR "AtlasFish: expected bundled Expat target is missing")
endif()
get_target_property(_atlasfish_expat_source_dir expat SOURCE_DIR)
if(NOT _atlasfish_expat_source_dir STREQUAL "${CMAKE_SOURCE_DIR}/3party/expat/expat")
  message(FATAL_ERROR "AtlasFish: unexpected Expat target source directory")
endif()
set_target_properties(expat PROPERTIES UNITY_BUILD OFF)
message(STATUS "AtlasFish: bundled Expat UNITY_BUILD=OFF (separate C files)")
unset(_atlasfish_expat_source_dir)
