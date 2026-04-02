cmake_minimum_required(VERSION 3.13)

project(tizen_360_video_player)

set(PLUGIN_NAME "tizen_360_video_player_plugin")

# ── Source files ──────────────────────────────────────────────────────────────
add_library(${PLUGIN_NAME} SHARED
  src/tizen_360_video_player_plugin.cc
  src/tizen_360_view.cc
  src/gl_sphere_renderer.cc
)

# ── Flutter Tizen headers ──────────────────────────────────────────────────────
# FLUTTER_MANAGED_DIR is injected by the flutter-tizen build system.
target_include_directories(${PLUGIN_NAME} PRIVATE
  ${FLUTTER_MANAGED_DIR}
  inc
  src
)

# ── Tizen system libraries ─────────────────────────────────────────────────────
# pkg-config is used to resolve Tizen NativeAPI headers / link flags.
find_package(PkgConfig REQUIRED)

pkg_check_modules(CAPI_MEDIA_PLAYER REQUIRED capi-media-player)
pkg_check_modules(ECORE_EVAS        REQUIRED ecore-evas)
pkg_check_modules(EVAS              REQUIRED evas)
pkg_check_modules(ECORE             REQUIRED ecore)
pkg_check_modules(GLESV2            REQUIRED glesv2)
pkg_check_modules(EGL               REQUIRED egl)
pkg_check_modules(DLOG              REQUIRED dlog)

target_include_directories(${PLUGIN_NAME} PRIVATE
  ${CAPI_MEDIA_PLAYER_INCLUDE_DIRS}
  ${ECORE_EVAS_INCLUDE_DIRS}
  ${EVAS_INCLUDE_DIRS}
  ${ECORE_INCLUDE_DIRS}
  ${GLESV2_INCLUDE_DIRS}
  ${EGL_INCLUDE_DIRS}
  ${DLOG_INCLUDE_DIRS}
)

target_link_libraries(${PLUGIN_NAME} PRIVATE
  ${CAPI_MEDIA_PLAYER_LIBRARIES}
  ${ECORE_EVAS_LIBRARIES}
  ${EVAS_LIBRARIES}
  ${ECORE_LIBRARIES}
  ${GLESV2_LIBRARIES}
  ${EGL_LIBRARIES}
  ${DLOG_LIBRARIES}
)

# ── Compiler flags ─────────────────────────────────────────────────────────────
target_compile_options(${PLUGIN_NAME} PRIVATE
  -Wall
  -Wextra
  -fvisibility=hidden
)

# Mark the plugin registration symbol as public so the flutter-tizen loader
# can find it.
set_target_properties(${PLUGIN_NAME} PROPERTIES
  CXX_STANDARD 17
  CXX_STANDARD_REQUIRED ON
)
