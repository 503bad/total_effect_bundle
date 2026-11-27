cmake_minimum_required(VERSION 3.28...3.30)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/common/bootstrap.cmake" NO_POLICY_SCOPE)

project(${_name} VERSION ${_version} LANGUAGES C CXX)

# The bundle has a dock (frontend API + Qt) on top of the three effect modules.
option(ENABLE_FRONTEND_API "Use obs-frontend-api for UI functionality" ON)
option(ENABLE_QT "Use Qt functionality" ON)

include(compilerconfig)
include(defaults)
include(helpers)

add_library(${CMAKE_PROJECT_NAME} MODULE)

# defaults.cmake downloaded OBS + Qt into ${CMAKE_CURRENT_SOURCE_DIR}/.deps. With a
# copied .deps tree find_package can miss those prefixes, so point at them.
if(NOT libobs_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.deps/cmake/libobsConfig.cmake")
  set(libobs_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.deps/cmake" CACHE PATH "Path to libobsConfig.cmake" FORCE)
endif()
if(NOT obs-frontend-api_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.deps/cmake/obs-frontend-apiConfig.cmake")
  set(obs-frontend-api_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.deps/cmake" CACHE PATH "Path to obs-frontend-apiConfig.cmake" FORCE)
endif()
file(GLOB _teb_qt6_dirs "${CMAKE_CURRENT_SOURCE_DIR}/.deps/obs-deps-qt6-*")
file(GLOB _teb_dep_dirs "${CMAKE_CURRENT_SOURCE_DIR}/.deps/obs-deps-2*")
list(APPEND CMAKE_PREFIX_PATH ${_teb_qt6_dirs} ${_teb_dep_dirs} "${CMAKE_CURRENT_SOURCE_DIR}/.deps")

find_package(libobs REQUIRED)
find_package(Freetype REQUIRED)
find_package(obs-frontend-api REQUIRED)
find_package(Qt6 COMPONENTS Widgets Core Network REQUIRED)

# --- Effect modules ---------------------------------------------------------
# The three former plugins are compiled unchanged as OBJECT libraries. Each gets
# a forced-include header that redirects obs_module_file()/obs_module_text()
# into its own data sub-folder (data/<name>/effects, data/<name>/locale), so
# effect files and locale keys that share a name across modules never clash.
function(teb_effect_module name)
  set(_lib teb_${name})
  file(GLOB_RECURSE _srcs CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/${name}/*.c")
  if(NOT WIN32)
    list(FILTER _srcs EXCLUDE REGEX ".*-win\\.c$")
  endif()
  add_library(${_lib} OBJECT ${_srcs})
  target_link_libraries(${_lib} PRIVATE OBS::libobs plugin-support ${ARGN})
  target_include_directories(${_lib} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/src/${name}")
  set(_ns "${CMAKE_CURRENT_SOURCE_DIR}/src/ns/teb-ns-${name}.h")
  if(MSVC)
    target_compile_options(${_lib} PRIVATE "/FI${_ns}")
  else()
    target_compile_options(${_lib} PRIVATE -include "${_ns}")
  endif()
  set_property(TARGET ${_lib} PROPERTY POSITION_INDEPENDENT_CODE ON)
  target_sources(${CMAKE_PROJECT_NAME} PRIVATE $<TARGET_OBJECTS:${_lib}>)
endfunction()

teb_effect_module(font Freetype::Freetype)
teb_effect_module(screen)
teb_effect_module(background)
teb_effect_module(transition)

# --- Bundle core + dock -----------------------------------------------------
target_link_libraries(
  ${CMAKE_PROJECT_NAME}
  PRIVATE OBS::libobs OBS::obs-frontend-api Freetype::Freetype Qt6::Core Qt6::Widgets Qt6::Network
)
if(WIN32)
  target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE gdi32)
endif()
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES AUTOMOC ON AUTOUIC ON AUTORCC ON)
if(MSVC)
  target_link_options(${CMAKE_PROJECT_NAME} PRIVATE "/MAP")
endif()

target_sources(
  ${CMAKE_PROJECT_NAME}
  PRIVATE
    src/plugin-main.cpp
    src/teb-module.c
    src/teb-module.h
    src/teb-catalog.h
    src/dock/teb-dock.cpp
    src/dock/teb-dock.hpp
    src/dock/teb-cards.cpp
    src/dock/teb-cards.hpp
    src/dock/teb-style.hpp
    src/dock/teb-actions.cpp
    src/dock/teb-actions.hpp
    src/dock/teb-streamview.cpp
    src/dock/teb-streamview.hpp
    src/dock/teb-obsmic.cpp
    src/dock/teb-obsmic.hpp
)

set_target_properties_plugin(${CMAKE_PROJECT_NAME} PROPERTIES OUTPUT_NAME ${_name})

# --- Distribution layout (package/) ----------------------------------------
#   cmake --install <build> --config RelWithDebInfo --component dist --prefix package
#
# The plugin folder uses the OBS 33+ layout (flat module + data/), see
# https://obsproject.com/kb/legacy-plugin-developer-info . install.bat copies
# it to %ProgramData%\obs-studio\plugins\ (and rearranges it for OBS 32).
#
#   package/
#   ├─ total-effect-bundle/
#   │   ├─ total-effect-bundle.dll / .pdb
#   │   └─ data/
#   │       ├─ locale/            dock strings
#   │       ├─ font/              Font Effect Tools (effects, locale)
#   │       ├─ screen/            Screen Effect Tools (effects, locale)
#   │       ├─ background/        Background Effect Tools (effects, locale)
#   │       └─ streamview/        StreamView Editor server (node, app)
#   ├─ install.bat
#   ├─ README.md
#   ├─ LICENSE
#   └─ SOURCE-NOTICE.txt
install(
  TARGETS ${CMAKE_PROJECT_NAME}
  LIBRARY DESTINATION ${CMAKE_PROJECT_NAME} COMPONENT dist
  RUNTIME DESTINATION ${CMAKE_PROJECT_NAME} COMPONENT dist
)
if(MSVC)
  install(
    FILES "$<TARGET_PDB_FILE:${CMAKE_PROJECT_NAME}>"
    DESTINATION ${CMAKE_PROJECT_NAME}
    COMPONENT dist
    OPTIONAL
  )
endif()
install(
  DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/data/"
  DESTINATION ${CMAKE_PROJECT_NAME}/data
  COMPONENT dist
)
install(
  FILES "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
        "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
        "${CMAKE_CURRENT_SOURCE_DIR}/dist/SOURCE-NOTICE.txt"
        "${CMAKE_CURRENT_SOURCE_DIR}/dist/THIRD-PARTY-NOTICES.txt"
        "${CMAKE_CURRENT_SOURCE_DIR}/install.bat"
  DESTINATION .
  COMPONENT dist
)

# --- StreamView Editor server (data/streamview/) -----------------------------
# The editor / overlay web app and its Node core are taken from the
# stream_view_editor project at install time (not copied into this repo), plus
# the bundle's own additions in streamview/ and a node.exe to run the core.
set(STREAMVIEW_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../stream_view_editor"
    CACHE PATH "stream_view_editor checkout to bundle")
set(STREAMVIEW_NODE_EXE "$ENV{ProgramFiles}/nodejs/node.exe" CACHE FILEPATH "node.exe to bundle")
set(_sv_app "${CMAKE_PROJECT_NAME}/data/streamview/app")
if(EXISTS "${STREAMVIEW_SOURCE_DIR}/src/main/core.js")
  install(DIRECTORY "${STREAMVIEW_SOURCE_DIR}/src/main" DESTINATION "${_sv_app}/src" COMPONENT dist)
  install(DIRECTORY "${STREAMVIEW_SOURCE_DIR}/web" "${STREAMVIEW_SOURCE_DIR}/assets" DESTINATION "${_sv_app}" COMPONENT dist)
  install(DIRECTORY "${STREAMVIEW_SOURCE_DIR}/vendor/sherpa-onnx-win-x64" DESTINATION "${_sv_app}/vendor" COMPONENT dist)
  install(DIRECTORY "${STREAMVIEW_SOURCE_DIR}/node_modules/sherpa-onnx-node" DESTINATION "${_sv_app}/node_modules" COMPONENT dist)
  install(FILES "${STREAMVIEW_SOURCE_DIR}/package.json" "${STREAMVIEW_SOURCE_DIR}/LICENSE" DESTINATION "${_sv_app}" COMPONENT dist)
  # Bundle additions (part.html / part.js / serve-obs.js) go on top.
  install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/streamview/" DESTINATION "${_sv_app}" COMPONENT dist)
else()
  message(WARNING "stream_view_editor not found at ${STREAMVIEW_SOURCE_DIR}: StreamView parts will be missing from the package")
endif()
if(EXISTS "${STREAMVIEW_NODE_EXE}")
  get_filename_component(_node_dir "${STREAMVIEW_NODE_EXE}" DIRECTORY)
  install(PROGRAMS "${STREAMVIEW_NODE_EXE}" DESTINATION "${CMAKE_PROJECT_NAME}/data/streamview/node" COMPONENT dist)
  if(EXISTS "${_node_dir}/LICENSE")
    install(FILES "${_node_dir}/LICENSE" DESTINATION "${CMAKE_PROJECT_NAME}/data/streamview/node" COMPONENT dist)
  endif()
else()
  message(WARNING "node.exe not found at ${STREAMVIEW_NODE_EXE}: StreamView server will not start")
endif()
