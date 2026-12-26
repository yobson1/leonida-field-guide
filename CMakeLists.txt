cmake_minimum_required(VERSION 3.30)
project(LeonidaFieldGuide VERSION 0.15.10 LANGUAGES CXX)

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  message(FATAL_ERROR "Configure with -DCMAKE_CXX_COMPILER=clang++")
endif()

set(SDK "${CMAKE_CURRENT_SOURCE_DIR}/../PengVIn/crates/pengvin-mod/include"
    CACHE PATH "PengVIn mod SDK include directory")
if(NOT EXISTS "${SDK}/pengvin_mod.h")
  message(FATAL_ERROR "Set -DSDK to the directory containing pengvin_mod.h")
endif()

add_library(guide OBJECT
  src/game.cpp
  src/cards.cpp
  src/field_positions.cpp
  src/field_labels.cpp
  src/settings.cpp
  src/interior.cpp
  src/pickup_menu.cpp
  src/collectibles.cpp
  src/registry.cpp
  src/locations.cpp
  src/legend.cpp
  src/markers.cpp
  src/mod.cpp
)
option(GUIDE_SCAN_CARDS "Log streaming card placements for development" OFF)
option(GUIDE_CARD_TOUR "Visit diagnostic card targets and log live coordinates" OFF)
if(GUIDE_CARD_TOUR)
  if(GUIDE_SCAN_CARDS)
    message(FATAL_ERROR "Run the card tour separately from the streaming survey")
  endif()
  target_sources(guide PRIVATE src/pickup_tour.cpp)
  target_compile_definitions(guide PUBLIC GUIDE_CARD_TOUR)
endif()
if(GUIDE_SCAN_CARDS)
  target_sources(guide PRIVATE src/metadata.cpp)
  target_compile_definitions(guide PUBLIC GUIDE_SCAN_CARDS)
endif()
target_include_directories(guide PUBLIC src "${SDK}")
target_compile_features(guide PUBLIC cxx_std_26)
target_compile_options(guide PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(guide PRIVATE GUIDE_VERSION="${PROJECT_VERSION}")
set_target_properties(guide PROPERTIES
  POSITION_INDEPENDENT_CODE ON
  CXX_EXTENSIONS OFF
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
)

add_library(leonida_field_guide MODULE)
target_link_libraries(leonida_field_guide PRIVATE guide)
set(dist "${CMAKE_CURRENT_SOURCE_DIR}/dist")
set_target_properties(leonida_field_guide PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${dist}/$<0:>")
configure_file(mod.toml.in "${dist}/mod.toml" @ONLY)

include(CTest)
if(BUILD_TESTING)
  add_executable(guide_tests tests/guide_tests.cpp)
  target_link_libraries(guide_tests PRIVATE guide)
  target_compile_options(guide_tests PRIVATE -UNDEBUG)
  set_target_properties(guide_tests PROPERTIES CXX_EXTENSIONS OFF)
  add_test(NAME guide COMMAND guide_tests)
  add_executable(module_test tests/module_test.cpp)
  target_compile_features(module_test PRIVATE cxx_std_26)
  target_include_directories(module_test PRIVATE "${SDK}")
  target_link_libraries(module_test PRIVATE ${CMAKE_DL_LIBS})
  add_dependencies(module_test leonida_field_guide)
  add_test(NAME module_load COMMAND module_test $<TARGET_FILE:leonida_field_guide>)
endif()
