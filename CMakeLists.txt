# 3.20: `cmake -E rm` (3.17) and `ctest --test-dir` (3.20), both used here and in CI.
cmake_minimum_required(VERSION 3.20)

project(logshare_pi VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# OpenCPN 5.12 on Windows is Win32 and loads wxmsw32u_*_vc14x.dll with /MD.
if(MSVC)
  add_compile_options(/utf-8)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
endif()

option(LOGSHARE_BUILD_TESTS "Build the core tests" ON)
option(LOGSHARE_BUILD_PLUGIN "Build the OpenCPN plugin logshare_pi" ON)

# Own plugin catalog: CI gives each build a unique tarball name (OpenCPN
# caches tarballs by name) and points tarball-url at the right release
# (latest or pr-<N>). Empty values keep the plain names and the latest URL.
set(LOGSHARE_VERSION_SUFFIX "" CACHE STRING "Suffix of the metadata <version> (e.g. +pr2.5 in a PR build)")
set(LOGSHARE_FILE_SUFFIX "" CACHE STRING "Suffix of the tarball name (e.g. .pr2.5 or .b41)")
set(LOGSHARE_TARBALL_BASE_URL "" CACHE STRING "Release holding the tarball (default: .../releases/download/latest)")
if(LOGSHARE_TARBALL_BASE_URL STREQUAL "")
  set(LOGSHARE_TARBALL_BASE_URL "https://github.com/linuzz/logshare_pi/releases/download/latest")
endif()
if(LOGSHARE_FILE_SUFFIX MATCHES "[+ /]")
  message(FATAL_ERROR "LOGSHARE_FILE_SUFFIX cannot hold +, space or /: ${LOGSHARE_FILE_SUFFIX}")
endif()
set(LOGSHARE_PKG_VERSION "${PROJECT_VERSION}${LOGSHARE_VERSION_SUFFIX}")

find_package(Python3 COMPONENTS Interpreter REQUIRED)

# Testable logic, without wx: a static core library under the plugin.
add_library(logshare_core STATIC
            src/core/log_locator.cpp
            src/core/log_keeper.cpp
            src/core/log_filter.cpp
            src/core/share_choice.cpp)
target_include_directories(logshare_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/core")
if(MSVC)
  target_compile_options(logshare_core PRIVATE /utf-8 /W4 /EHsc)
else()
  target_compile_options(logshare_core PRIVATE -Wall -Wextra -Wpedantic)
endif()
set(LOGSHARE_CORE_LIB logshare_core)

if(LOGSHARE_BUILD_TESTS)
  enable_testing()
  foreach(_test log_locator log_keeper log_filter share_choice)
    add_executable(test_${_test} tests/test_${_test}.cpp)
    target_include_directories(test_${_test} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    target_link_libraries(test_${_test} PRIVATE logshare_core)
    if(MSVC)
      target_compile_options(test_${_test} PRIVATE /utf-8 /W4 /EHsc)
    else()
      target_compile_options(test_${_test} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME ${_test} COMMAND test_${_test})
  endforeach()
  add_test(NAME icon COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_icon.py")
  add_test(NAME no_network COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_no_network.py")
  add_test(NAME make_catalog COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_make_catalog.py")
  add_test(NAME open_folder COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_open_folder.py")
  add_test(NAME jni_signatures COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_jni_signatures.py")
  add_test(NAME metadata COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_metadata.py")
endif()

if(LOGSHARE_BUILD_PLUGIN)
  if(ANDROID)
    set(LOGSHARE_ANDROID_COMMON "" CACHE PATH
        "Root of OCPNAndroidCommon, with static wxQt and the API 1.18 libgorp.so")
    if(LOGSHARE_ANDROID_COMMON STREQUAL "")
      message(FATAL_ERROR
        "The Android build needs -DLOGSHARE_ANDROID_COMMON=<OCPNAndroidCommon directory>.")
    endif()
    set(_android_root "${LOGSHARE_ANDROID_COMMON}")
    if(EXISTS "${_android_root}/OCPNAndroidCommon-master/wxWidgets/include/wx/wx.h")
      set(_android_root "${_android_root}/OCPNAndroidCommon-master")
    endif()
    if(NOT EXISTS "${_android_root}/wxWidgets/include/wx/wx.h")
      message(FATAL_ERROR "wx/wx.h not found in ${_android_root}/wxWidgets/include")
    endif()
    file(GLOB _wx_setup_dirs "${_android_root}/wxWidgets/libarm64/wx/include/arm-linux-*-static-*")
    if(NOT _wx_setup_dirs)
      message(FATAL_ERROR "setup.h of the static arm64 wxQt not found in ${_android_root}")
    endif()
    list(GET _wx_setup_dirs 0 _wx_setup_dir)
    set(_qt_base "${_android_root}/qt5/build_arm64_O3/qtbase")
    set(_libgorp "${_android_root}/opencpn/API-118/libarm64/libgorp.so")
    if(NOT EXISTS "${_libgorp}")
      message(FATAL_ERROR "API 1.18 arm64 libgorp.so not found at ${_libgorp}")
    endif()
    foreach(_qt_lib Qt5Core Qt5OpenGL Qt5Widgets Qt5Gui Qt5AndroidExtras)
      if(NOT EXISTS "${_qt_base}/lib/lib${_qt_lib}.so")
        message(FATAL_ERROR "Missing ${_qt_base}/lib/lib${_qt_lib}.so")
      endif()
    endforeach()
    # src/android_share.cpp calls JNI through Qt5AndroidExtras. The headers in
    # qtbase/include/QtAndroidExtras only forward to the module's sources.
    if(NOT EXISTS "${_android_root}/qt5/qtandroidextras/src/androidextras/jni/qandroidjniobject.h")
      message(FATAL_ERROR "Missing Qt5AndroidExtras sources in ${_android_root}/qt5/qtandroidextras/src/androidextras")
    endif()
  elseif(WIN32)
    set(wxWidgets_USE_UNICODE ON)
    set(wxWidgets_USE_STATIC OFF)
    set(wxWidgets_USE_UNIVERSAL OFF)
    if(NOT wxWidgets_CONFIGURATION)
      set(wxWidgets_CONFIGURATION mswu)
    endif()
  endif()

  if(NOT ANDROID)
    find_package(wxWidgets REQUIRED COMPONENTS core base)
    include(${wxWidgets_USE_FILE})
  endif()

  set(LOGSHARE_PLUGIN_SOURCES
      src/logshare_pi.cpp)
  if(WIN32)
    list(APPEND LOGSHARE_PLUGIN_SOURCES src/logshare_pi.rc)
  endif()
  if(ANDROID)
    # Share sheet through JNI (Qt5AndroidExtras) and the chooser.
    list(APPEND LOGSHARE_PLUGIN_SOURCES src/android_share.cpp src/chooser_dialog.cpp)
  else()
    # Desktop fallback: the button opens the log folder.
    list(APPEND LOGSHARE_PLUGIN_SOURCES src/open_folder.cpp)
  endif()

  add_library(logshare_pi SHARED ${LOGSHARE_PLUGIN_SOURCES})
  target_include_directories(logshare_pi PRIVATE
                             "${CMAKE_CURRENT_SOURCE_DIR}/src"
                             "${CMAKE_CURRENT_SOURCE_DIR}/src/core"
                             "${CMAKE_CURRENT_SOURCE_DIR}/libs/opencpn-api")
  if(ANDROID)
    target_include_directories(logshare_pi BEFORE PRIVATE
                               "${_wx_setup_dir}"
                               "${_android_root}/wxWidgets/include"
                               "${_qt_base}/include"
                               "${_qt_base}/include/QtCore"
                               "${_qt_base}/include/QtGui"
                               "${_qt_base}/include/QtWidgets"
                               "${_qt_base}/include/QtOpenGL"
                               "${_qt_base}/include/QtAndroidExtras")
    target_link_libraries(logshare_pi PRIVATE
                          ${LOGSHARE_CORE_LIB}
                          "${_libgorp}"
                          "${_qt_base}/lib/libQt5Core.so"
                          "${_qt_base}/lib/libQt5OpenGL.so"
                          "${_qt_base}/lib/libQt5Widgets.so"
                          "${_qt_base}/lib/libQt5Gui.so"
                          "${_qt_base}/lib/libQt5AndroidExtras.so"
                          GLESv2
                          EGL
                          log
                          z)
    target_compile_definitions(logshare_pi PRIVATE
                               LOGSHARE_VERSION="${PROJECT_VERSION}"
                               __WXQT__
                               __OCPN__ANDROID__
                               ocpnUSE_GLES
                               ocpnUSE_GL
                               USE_ANDROID_GLES2
                               USE_GLSL
                               QT_WIDGETS_LINUX
                               QT_NO_KEYWORDS)
  else()
    target_link_libraries(logshare_pi PRIVATE ${LOGSHARE_CORE_LIB} ${wxWidgets_LIBRARIES})
    target_compile_definitions(logshare_pi PRIVATE LOGSHARE_VERSION="${PROJECT_VERSION}")
  endif()

  if(MSVC)
    target_compile_options(logshare_pi PRIVATE /utf-8 /W3 /EHsc)
    target_compile_definitions(logshare_pi PRIVATE WXUSINGDLL UNICODE _UNICODE MAKING_PLUGIN NOMINMAX)
    if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
      message(FATAL_ERROR "logshare_pi for OpenCPN 5.12 on Windows is Win32. Reconfigure with -A Win32.")
    endif()
    target_link_libraries(logshare_pi PRIVATE
                          "${CMAKE_CURRENT_SOURCE_DIR}/libs/opencpn-api/msvc-wx32/opencpn.lib")
    set_target_properties(logshare_pi PROPERTIES
                          PREFIX ""
                          OUTPUT_NAME "logshare_pi"
                          SUFFIX ".dll")
  elseif(ANDROID)
    target_compile_options(logshare_pi PRIVATE -Wall -Wextra -Wno-unused-parameter)
    # libgorp.so exports API 1.18 and the wxQt linked statically into it.
    # 16 KiB pages: OpenCPN 5.14 on recent Android loads the .so that way.
    target_link_options(logshare_pi PRIVATE
                        "LINKER:-z,max-page-size=16384"
                        "LINKER:-z,common-page-size=16384")
    set_target_properties(logshare_pi PROPERTIES
                          PREFIX "lib"
                          OUTPUT_NAME "logshare_pi"
                          NO_SONAME ON
                          SKIP_BUILD_RPATH ON)
  else()
    target_compile_options(logshare_pi PRIVATE -Wall -Wextra -Wno-unused-parameter)
    # The OpenCPN API is resolved when OpenCPN loads the .so.
    target_link_options(logshare_pi PRIVATE "LINKER:--unresolved-symbols=ignore-all")
    set_target_properties(logshare_pi PROPERTIES
                          PREFIX "lib"
                          OUTPUT_NAME "logshare_pi"
                          NO_SONAME ON
                          SKIP_BUILD_RPATH ON)
  endif()

  if(WIN32 AND wxWidgets_LIB_DIR)
    target_include_directories(logshare_pi BEFORE PRIVATE "${wxWidgets_LIB_DIR}/mswu")
  endif()

  # The three toolbar states, installed in <plugin data dir>/data/.
  set(LOGSHARE_TOOLBAR_SVGS logshare.svg logshare_rollover.svg logshare_toggled.svg)

  if(WIN32)
    set(LOGSHARE_TARGET "msvc-wx32")
    set(LOGSHARE_TARGET_VERSION "10")
    set(LOGSHARE_TARGET_ARCH "x86")
    set(LOGSHARE_PKG_NAME "logshare_pi-${PROJECT_VERSION}${LOGSHARE_FILE_SUFFIX}_${LOGSHARE_TARGET}-${LOGSHARE_TARGET_VERSION}-${LOGSHARE_TARGET_ARCH}")
    set(LOGSHARE_TARBALL_URL "${LOGSHARE_TARBALL_BASE_URL}/${LOGSHARE_PKG_NAME}.tar.gz")
    # The template is UTF-8; the packaged metadata is Windows-1252, because
    # OpenCPN 5.12 shows summary/description with wxString(const char*).
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/metadata.xml.in"
                   "${CMAKE_CURRENT_BINARY_DIR}/metadata.utf8.xml" @ONLY)
    set(LOGSHARE_PKG_DIR "${CMAKE_CURRENT_BINARY_DIR}/package")
    set(LOGSHARE_DATA_DIR "${LOGSHARE_PKG_DIR}/${LOGSHARE_PKG_NAME}/plugins/logshare_pi/data")
    set(LOGSHARE_LIB_DEST "${LOGSHARE_PKG_DIR}/${LOGSHARE_PKG_NAME}/plugins/logshare_pi.dll")
    set(LOGSHARE_METADATA_STEP
        COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/cmake/write_win_metadata.py"
                "${CMAKE_CURRENT_BINARY_DIR}/metadata.utf8.xml"
                "${CMAKE_CURRENT_BINARY_DIR}/metadata.xml"
                "${LOGSHARE_TARBALL_BASE_URL}")
  else()
    if(ANDROID)
      # OpenCPN Android arm64 compares these three fields. target-version 16
      # is the value the app writes, not the NDK API (the toolchain is API 21).
      set(LOGSHARE_TARGET "android-arm64")
      set(LOGSHARE_TARGET_VERSION "16")
      set(LOGSHARE_TARGET_ARCH "arm64")
    else()
      # OpenCPN 5.12 on Ubuntu 24.04 writes ubuntu-x86_64; the Flathub
      # Flatpak uses flatpak-x86_64 and the runtime version (25.08). A
      # Flatpak build overrides these on the cmake line.
      set(LOGSHARE_TARGET "ubuntu-x86_64" CACHE STRING
          "Plugin Manager target on Linux (ubuntu-x86_64 or flatpak-x86_64)")
      set(LOGSHARE_TARGET_VERSION "24.04" CACHE STRING
          "Linux target version (24.04 native Ubuntu, 25.08 Flathub Flatpak)")
      set(LOGSHARE_TARGET_ARCH "x86_64" CACHE STRING "Linux target architecture")
      if(LOGSHARE_TARGET STREQUAL "" OR LOGSHARE_TARGET_VERSION STREQUAL "" OR LOGSHARE_TARGET_ARCH STREQUAL "")
        message(FATAL_ERROR "LOGSHARE_TARGET, LOGSHARE_TARGET_VERSION and LOGSHARE_TARGET_ARCH cannot be empty.")
      endif()
    endif()
    set(LOGSHARE_PKG_NAME "logshare_pi-${PROJECT_VERSION}${LOGSHARE_FILE_SUFFIX}_${LOGSHARE_TARGET}-${LOGSHARE_TARGET_VERSION}-${LOGSHARE_TARGET_ARCH}")
    set(LOGSHARE_TARBALL_URL "${LOGSHARE_TARBALL_BASE_URL}/${LOGSHARE_PKG_NAME}.tar.gz")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/metadata.xml.in"
                   "${CMAKE_CURRENT_BINARY_DIR}/metadata.xml" @ONLY)
    set(LOGSHARE_PKG_DIR "${CMAKE_CURRENT_BINARY_DIR}/package")
    set(LOGSHARE_DATA_DIR "${LOGSHARE_PKG_DIR}/${LOGSHARE_PKG_NAME}/share/opencpn/plugins/logshare_pi/data")
    set(LOGSHARE_LIB_DEST "${LOGSHARE_PKG_DIR}/${LOGSHARE_PKG_NAME}/lib/opencpn/$<TARGET_FILE_NAME:logshare_pi>")
    set(LOGSHARE_METADATA_STEP)
  endif()

  set(LOGSHARE_SVG_STEPS)
  foreach(_svg IN LISTS LOGSHARE_TOOLBAR_SVGS)
    list(APPEND LOGSHARE_SVG_STEPS
         COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/data/${_svg}" "${LOGSHARE_DATA_DIR}/${_svg}")
  endforeach()

  get_filename_component(LOGSHARE_LIB_DEST_DIR "${LOGSHARE_LIB_DEST}" DIRECTORY)
  add_custom_target(package_plugin
    ${LOGSHARE_METADATA_STEP}
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${LOGSHARE_PKG_DIR}"
    COMMAND ${CMAKE_COMMAND} -E rm -f "${CMAKE_CURRENT_BINARY_DIR}/${LOGSHARE_PKG_NAME}.tar.gz"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${LOGSHARE_DATA_DIR}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${LOGSHARE_LIB_DEST_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:logshare_pi>" "${LOGSHARE_LIB_DEST}"
    ${LOGSHARE_SVG_STEPS}
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_BINARY_DIR}/metadata.xml"
            "${LOGSHARE_PKG_DIR}/${LOGSHARE_PKG_NAME}/metadata.xml"
    COMMAND ${CMAKE_COMMAND} -E chdir "${LOGSHARE_PKG_DIR}"
            ${CMAKE_COMMAND} -E tar "cfz" "${CMAKE_CURRENT_BINARY_DIR}/${LOGSHARE_PKG_NAME}.tar.gz"
            --format=gnutar "${LOGSHARE_PKG_NAME}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    DEPENDS logshare_pi
    COMMENT "Builds the Plugin Manager tarball (${LOGSHARE_PKG_NAME}.tar.gz)"
    VERBATIM)
endif()
