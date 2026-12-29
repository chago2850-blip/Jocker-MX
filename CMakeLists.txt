# SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.21)

project(JockerMX VERSION 1.2.1 DESCRIPTION "Software DJ libre" LANGUAGES C CXX)
set(JOCKER_VERSION_STRING "1.2.1")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Concurrent Sql Network)
qt_standard_project_setup()

# --- Terceros ---------------------------------------------------------------
# Rubber Band (GPL-2.0-or-later): estiramiento de tiempo para "key lock"
add_library(rubberband STATIC third_party/rubberband/single/RubberBandSingle.cpp)
target_include_directories(rubberband PUBLIC third_party/rubberband)
if(MSVC)
  target_compile_definitions(rubberband PRIVATE _USE_MATH_DEFINES NOMINMAX)
endif()
if(APPLE)
  target_link_libraries(rubberband PUBLIC "-framework Accelerate")
endif()

# miniaudio (dominio público / MIT-0): E/S de audio multiplataforma y decodificación
add_library(miniaudio STATIC src/engine/ma_impl.c)
target_include_directories(miniaudio PUBLIC third_party/miniaudio)
if(ANDROID)
  target_link_libraries(miniaudio PUBLIC ${CMAKE_DL_LIBS} m log)
elseif(UNIX AND NOT APPLE)
  target_link_libraries(miniaudio PUBLIC ${CMAKE_DL_LIBS} pthread m)
elseif(APPLE)
  target_link_libraries(miniaudio PUBLIC "-framework CoreFoundation" "-framework CoreAudio" "-framework AudioToolbox")
endif()

# RtMidi (MIT): entrada MIDI multiplataforma
add_library(rtmidi STATIC third_party/rtmidi/RtMidi.cpp)
target_include_directories(rtmidi PUBLIC third_party/rtmidi)
if(APPLE)
  target_compile_definitions(rtmidi PUBLIC __MACOSX_CORE__)
  target_link_libraries(rtmidi PUBLIC "-framework CoreMIDI" "-framework CoreAudio" "-framework CoreFoundation")
elseif(WIN32)
  target_compile_definitions(rtmidi PUBLIC __WINDOWS_MM__)
  target_link_libraries(rtmidi PUBLIC winmm)
elseif(ANDROID)
  target_compile_definitions(rtmidi PUBLIC __RTMIDI_DUMMY__)
else()
  find_package(ALSA)
  if(ALSA_FOUND)
    target_compile_definitions(rtmidi PUBLIC __LINUX_ALSA__)
    target_link_libraries(rtmidi PUBLIC ALSA::ALSA pthread)
  else()
    target_compile_definitions(rtmidi PUBLIC __RTMIDI_DUMMY__)
  endif()
endif()

# Codificadores para transmisión en vivo: Opus (BSD-3, sólo C genérico) y Shine MP3 (LGPL-2.0+)
file(STRINGS third_party/opus/SOURCES.txt JX_OPUS_SOURCES)
list(TRANSFORM JX_OPUS_SOURCES PREPEND third_party/opus/)
add_library(jxopus STATIC ${JX_OPUS_SOURCES})
target_include_directories(jxopus PUBLIC third_party/opus/include
  PRIVATE third_party/opus/celt third_party/opus/silk third_party/opus/silk/float third_party/opus/src third_party/opus)
target_compile_definitions(jxopus PRIVATE OPUS_BUILD USE_ALLOCA)
if(NOT MSVC)
  target_compile_definitions(jxopus PRIVATE HAVE_LRINTF HAVE_LRINT)
  target_compile_options(jxopus PRIVATE -w)
endif()
set_target_properties(jxopus PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(UNIX AND NOT APPLE)
  target_link_libraries(jxopus PRIVATE m)
endif()
# Códigos QR (MIT)
add_library(jxqr STATIC third_party/qrcodegen/qrcodegen.cpp)
target_include_directories(jxqr PUBLIC third_party/qrcodegen)
set_target_properties(jxqr PROPERTIES POSITION_INDEPENDENT_CODE ON)
file(GLOB JX_SHINE_SOURCES third_party/shine/*.c)
add_library(jxshine STATIC ${JX_SHINE_SOURCES})
target_include_directories(jxshine PUBLIC third_party/shine)
if(NOT MSVC)
  target_compile_options(jxshine PRIVATE -w)
endif()
set_target_properties(jxshine PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Codificadores para video en vivo (RTMP): H.264 con openh264 (BSD-2, sin ensamblador) y AAC con FAAC (LGPL-2.1+)
file(GLOB JX_H264_SOURCES
  third_party/openh264/codec/common/src/*.cpp
  third_party/openh264/codec/encoder/core/src/*.cpp
  third_party/openh264/codec/encoder/plus/src/*.cpp
  third_party/openh264/codec/processing/src/*/*.cpp)
add_library(jxh264 STATIC ${JX_H264_SOURCES})
target_include_directories(jxh264 PUBLIC third_party/openh264/codec/api/wels
  PRIVATE third_party/openh264/codec/common/inc third_party/openh264/codec/encoder/core/inc
          third_party/openh264/codec/encoder/plus/inc third_party/openh264/codec/processing/interface
          third_party/openh264/codec/processing/src/common third_party/openh264/codec/processing/src/adaptivequantization
          third_party/openh264/codec/processing/src/downsample third_party/openh264/codec/processing/src/scrolldetection
          third_party/openh264/codec/processing/src/vaacalc)
set_target_properties(jxh264 PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
  target_compile_options(jxh264 PRIVATE /w)
  target_compile_definitions(jxh264 PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(jxh264 PRIVATE -w)
endif()
find_package(Threads REQUIRED)
target_link_libraries(jxh264 PUBLIC Threads::Threads)

file(GLOB JX_FAAC_SOURCES third_party/faac/libfaac/*.c)
add_library(jxfaac STATIC ${JX_FAAC_SOURCES})
target_include_directories(jxfaac PUBLIC third_party/faac/include PRIVATE third_party/faac third_party/faac/libfaac)
target_compile_definitions(jxfaac PUBLIC FAACAPI=)
set_target_properties(jxfaac PROPERTIES POSITION_INDEPENDENT_CODE ON C_STANDARD 11)
if(MSVC)
  target_compile_options(jxfaac PRIVATE /FI${CMAKE_CURRENT_SOURCE_DIR}/third_party/faac/config.h /w)
  target_compile_definitions(jxfaac PRIVATE _CRT_SECURE_NO_WARNINGS _USE_MATH_DEFINES)
else()
  target_compile_options(jxfaac PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/third_party/faac/config.h -w)
endif()
if(UNIX AND NOT APPLE)
  target_link_libraries(jxfaac PRIVATE m)
endif()

# Decodificador del sistema para AAC/M4A (AudioToolbox / Media Foundation / FFmpeg)
add_library(jxplatformdec INTERFACE)
if(APPLE)
  target_link_libraries(jxplatformdec INTERFACE "-framework AudioToolbox" "-framework CoreFoundation")
elseif(WIN32)
  target_link_libraries(jxplatformdec INTERFACE mfplat mfreadwrite mfuuid ole32)
elseif(NOT ANDROID)
  find_package(PkgConfig)
  if(PkgConfig_FOUND)
    pkg_check_modules(FFMPEG IMPORTED_TARGET libavformat libavcodec libavutil libswresample)
  endif()
  if(FFMPEG_FOUND)
    target_compile_definitions(jxplatformdec INTERFACE JX_HAVE_FFMPEG)
    target_link_libraries(jxplatformdec INTERFACE PkgConfig::FFMPEG)
    message(STATUS "AAC/M4A mediante FFmpeg ${FFMPEG_libavcodec_VERSION}")
  else()
    message(WARNING "FFmpeg no encontrado: sin soporte AAC/M4A en Linux")
  endif()
endif()

# Video en los decks y decodificador de respaldo (Qt Multimedia; opcional)
option(JOCKER_VIDEO "Video en los decks (Qt Multimedia)" ON)
if(JOCKER_VIDEO)
  find_package(Qt6 6.4 QUIET COMPONENTS Multimedia)
endif()
if(JOCKER_VIDEO AND TARGET Qt6::Multimedia)
  target_compile_definitions(jxplatformdec INTERFACE JX_HAVE_VIDEO)
  target_link_libraries(jxplatformdec INTERFACE Qt6::Multimedia)
  message(STATUS "Video mediante Qt Multimedia ${Qt6Multimedia_VERSION}")
else()
  message(WARNING "Qt Multimedia no encontrado: Jocker-MX se compila sin video")
endif()

# Ableton Link (GPL-2.0-or-later) con Asio independiente (BSL-1.0): tempo compartido por la red local
option(JOCKER_LINK "Ableton Link" ON)
add_library(jxlink INTERFACE)
if(JOCKER_LINK)
  include(third_party/link/cmake_include/ConfigureAbletonLink.cmake)
  ConfigureAbletonLink(${CMAKE_CURRENT_SOURCE_DIR}/third_party/link)
  target_link_libraries(jxlink INTERFACE Ableton::Link)
  target_compile_definitions(jxlink INTERFACE JX_HAVE_LINK)
  if(WIN32)
    target_compile_definitions(jxlink INTERFACE _WIN32_WINNT=0x0601)
    target_link_libraries(jxlink INTERFACE iphlpapi ws2_32 mswsock)
  endif()
endif()

# SRT (MPL-2.0): transmisión de video de baja latencia; sin cifrado (no hace falta OpenSSL)
option(JOCKER_SRT "Transmisión por SRT" ON)
add_library(jxsrt INTERFACE)
if(JOCKER_SRT)
  foreach(opt ENABLE_APPS ENABLE_SHARED ENABLE_ENCRYPTION ENABLE_BONDING ENABLE_TESTING ENABLE_UNITTESTS ENABLE_EXAMPLES
              ENABLE_LOGGING ENABLE_CXX_DEPS)
    set(${opt} OFF CACHE BOOL "" FORCE)
  endforeach()
  set(ENABLE_STATIC ON CACHE BOOL "" FORCE)
  set(ENABLE_STDCXX_SYNC ON CACHE BOOL "" FORCE)
  set(_jx_saved_std ${CMAKE_CXX_STANDARD})
  add_subdirectory(third_party/srt EXCLUDE_FROM_ALL)
  set(CMAKE_CXX_STANDARD ${_jx_saved_std})
  set_target_properties(srt_static PROPERTIES POSITION_INDEPENDENT_CODE ON)
  target_link_libraries(jxsrt INTERFACE srt_static)
  target_include_directories(jxsrt INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/srt/srtcore
                                             ${CMAKE_CURRENT_BINARY_DIR}/third_party/srt)
  target_compile_definitions(jxsrt INTERFACE JX_HAVE_SRT)
  if(WIN32)
    target_link_libraries(jxsrt INTERFACE ws2_32)
    # logging_api.h incluye «win/syslog_defs.h» en Windows
    target_include_directories(jxsrt INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/srt/common)
  endif()
endif()

# HIDAPI (BSD): controladores HID. Windows y macOS con sus backends; Linux con /dev/hidraw (src/control/hid_linux.cpp)
add_library(jxhid STATIC src/control/HidDescriptor.cpp)
target_include_directories(jxhid PUBLIC src/control third_party/hidapi/hidapi)
if(WIN32)
  target_sources(jxhid PRIVATE third_party/hidapi/windows/hid.c)
  target_include_directories(jxhid PRIVATE third_party/hidapi/windows)
  target_compile_definitions(jxhid PUBLIC JX_HAVE_HID)
elseif(APPLE AND NOT IOS)
  target_sources(jxhid PRIVATE third_party/hidapi/mac/hid.c)
  target_include_directories(jxhid PRIVATE third_party/hidapi/mac)
  target_link_libraries(jxhid PUBLIC "-framework IOKit" "-framework CoreFoundation")
  target_compile_definitions(jxhid PUBLIC JX_HAVE_HID)
elseif(UNIX AND NOT ANDROID)
  target_sources(jxhid PRIVATE src/control/hid_linux.cpp)
  target_compile_definitions(jxhid PUBLIC JX_HAVE_HID)
endif()

# CLAP (MIT): encabezados para cargar efectos de terceros
add_library(jxclap INTERFACE)
target_include_directories(jxclap INTERFACE third_party/clap/include)

# --- Aplicación -------------------------------------------------------------
qt_add_executable(jocker-mx WIN32 MACOSX_BUNDLE
  src/main.cpp
  src/engine/Track.h
  src/engine/Biquad.h
  src/engine/Deck.h src/engine/Deck.cpp
  src/engine/AudioEngine.h src/engine/AudioEngine.cpp
  src/engine/Effects.h src/engine/Effects.cpp
  src/engine/ClapPlugin.h src/engine/ClapPlugin.cpp
  src/engine/Sampler.h src/engine/Sampler.cpp
  src/engine/Recorder.h src/engine/Recorder.cpp
  src/engine/MicChannel.h src/engine/MicChannel.cpp
  src/engine/MicInput.h src/engine/MicInput.cpp
  src/engine/Timecode.h src/engine/Timecode.cpp
  src/engine/DvsInput.h src/engine/DvsInput.cpp
  src/analysis/Analyzer.h src/analysis/Analyzer.cpp
  src/analysis/KeyDetector.h src/analysis/KeyDetector.cpp src/analysis/Structure.cpp
  src/analysis/PlatformDecoder.h src/analysis/PlatformDecoder.cpp
  src/library/TagReader.h src/library/TagReader.cpp
  src/library/LibraryDb.h src/library/LibraryDb.cpp
  src/library/Importers.h src/library/Importers.cpp
  src/remote/RemoteServer.h src/remote/RemoteServer.cpp
  src/app/CrashLog.h src/app/CrashLog.cpp
  src/stems/StemModel.h src/stems/StemModel.cpp
  src/stems/StemSeparator.h src/stems/StemSeparator.cpp
  src/stems/StemsService.h src/stems/StemsService.cpp
)

set_source_files_properties(qml/Theme.qml qml/Stage.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(jocker-mx
  URI JockerMX
  VERSION 1.0
  RESOURCE_PREFIX /
  SOURCES
    src/app/DeckController.h src/app/DeckController.cpp
    src/app/Mixer.h src/app/Mixer.cpp
    src/app/LibraryModel.h src/app/LibraryModel.cpp
    src/ui/WaveformItem.h src/ui/WaveformItem.cpp
    src/ui/TickRing.h src/ui/TickRing.cpp
    src/ui/CdgItem.h src/ui/CdgItem.cpp
    src/karaoke/Cdg.h src/karaoke/Cdg.cpp
    src/karaoke/Lrc.h src/karaoke/Lrc.cpp
    src/karaoke/Midi.h src/karaoke/Midi.cpp
    src/video/DeckVideo.h src/video/DeckVideo.cpp
    src/ui/VideoItem.h src/ui/VideoItem.cpp
    src/broadcast/Encoders.h src/broadcast/Encoders.cpp
    src/broadcast/Broadcaster.h src/broadcast/Broadcaster.cpp
    src/app/BroadcastController.h src/app/BroadcastController.cpp
    src/app/UiPrefs.h
    src/broadcast/LocalRadio.h src/broadcast/LocalRadio.cpp
    src/app/RadioController.h src/app/RadioController.cpp
    src/requests/RequestServer.h src/requests/RequestServer.cpp
    src/app/RequestsController.h src/app/RequestsController.cpp
    src/assistant/Suggester.h src/assistant/Suggester.cpp
    src/assistant/LyricsFinder.h src/assistant/LyricsFinder.cpp
    src/app/AssistantController.h src/app/AssistantController.cpp
    src/app/DvsController.h src/app/DvsController.cpp
    src/app/Language.h src/app/Language.cpp
    src/ui/QrItem.h src/ui/QrItem.cpp
    src/visuals/Spectrum.h src/visuals/Spectrum.cpp
    src/visuals/VisualRenderer.h src/visuals/VisualRenderer.cpp
    src/app/VisualController.h src/app/VisualController.cpp
    src/ui/VisualItem.h src/ui/VisualItem.cpp
    src/video/VideoPaint.h src/video/VideoPaint.cpp
    src/video/CameraOverlay.h src/video/CameraOverlay.cpp
    src/app/CameraController.h src/app/CameraController.cpp
    src/app/MicController.h src/app/MicController.cpp
    src/stream/Amf0.h src/stream/Amf0.cpp
    src/stream/Flv.h src/stream/Flv.cpp
    src/stream/Mp4.h src/stream/Mp4.cpp
    src/stream/Rtmp.h src/stream/Rtmp.cpp
    src/stream/MpegTs.h src/stream/MpegTs.cpp
    src/stream/SrtSender.h src/stream/SrtSender.cpp
    src/stream/MediaEncoders.h src/stream/MediaEncoders.cpp
    src/stream/VideoStreamer.h src/stream/VideoStreamer.cpp
    src/app/StreamController.h src/app/StreamController.cpp
    src/control/MidiManager.h src/control/MidiManager.cpp
    src/control/HidManager.h src/control/HidManager.cpp
    src/app/SamplerController.h src/app/SamplerController.cpp
    src/app/RecordingController.h src/app/RecordingController.cpp
    src/app/AutomixPlan.h src/app/AutomixPlan.cpp
    src/app/AutomixController.h src/app/AutomixController.cpp
    src/app/EventScheduler.h src/app/EventScheduler.cpp
    src/app/KaraokeController.h src/app/KaraokeController.cpp
    src/app/UpdateChecker.h src/app/UpdateChecker.cpp
    src/app/RemoteController.h src/app/RemoteController.cpp
    src/app/SandboxController.h src/app/SandboxController.cpp
    src/app/LinkController.h src/app/LinkController.cpp
    src/app/LightsController.h src/app/LightsController.cpp
  QML_FILES
    qml/Main.qml
    qml/Theme.qml
    qml/Stage.qml
    qml/VideoPanel.qml
    qml/BroadcastPanel.qml
    qml/DesktopUi.qml
    qml/TouchUi.qml
    qml/TouchDeck.qml
    qml/TouchMixer.qml
    qml/TouchLibrary.qml
    qml/TouchMore.qml
    qml/TouchPads.qml
    qml/TouchAutomix.qml
    qml/TouchKaraoke.qml
    qml/RadioPanel.qml
    qml/RequestsPanel.qml
    qml/RemotePanel.qml
    qml/LightsPanel.qml
    qml/DeckSelector.qml
    qml/PluginPopup.qml
    qml/AppNotices.qml
    qml/AssistantPanel.qml
    qml/DvsPanel.qml
    qml/StreamPanel.qml
    qml/CameraControls.qml
    qml/MicPanel.qml
    qml/TouchButton.qml
    qml/TouchFader.qml
    qml/nav.js
    qml/JxField.qml
    qml/Knob.qml
    qml/JxButton.qml
    qml/JxPanel.qml
    qml/JxWell.qml
    qml/JxChip.qml
    qml/FaderCap.qml
    qml/VuMeter.qml
    qml/DeckPanel.qml
    qml/JogWheel.qml
    qml/MixerPanel.qml
    qml/LibraryPanel.qml
    qml/TopBar.qml
    qml/AudioSettings.qml
    qml/PitchFader.qml
    qml/MidiDialog.qml
    qml/SamplerPanel.qml
    qml/AutomixPanel.qml
    qml/JxMenu.qml
    qml/JxMenuItem.qml
    qml/JxPrompt.qml
    qml/KaraokeView.qml
    qml/KaraokeScreen.qml
    qml/KaraokePanel.qml
  RESOURCES
    resources/icon-256.png
    resources/logo-3d-256.png
    resources/fonts/JockerSans-Medium.ttf
    resources/fonts/JockerSans-SemiBold.ttf
    resources/fonts/JockerSans-Bold.ttf
    resources/fonts/JockerSans-Black.ttf
    resources/ui/knob-base.png
    resources/ui/knob-pointer.png
    resources/ui/cap-v.png
    resources/ui/cap-h.png
    resources/ui/jog-base.png
    resources/ui/jog-dots.png
    resources/ui/meter-dots.png
    resources/ui/meter-gaps.png
    resources/mapeos/ddj-400.json
    resources/mapeos/ddj-flx4.json
    resources/mapeos/ddj-200.json
    resources/mapeos/ddj-sb3.json
    resources/mapeos/ddj-sb2.json
    resources/mapeos/inpulse-300.json
    resources/mapeos/starlight.json
    resources/mapeos/mixtrack-platinum-fx.json
    resources/mapeos/mixtrack-platinum.json
    resources/mapeos/mixtrack-pro-fx.json
    resources/mapeos/mixtrack-3.json
    resources/mapeos/party-mix.json
    resources/mapeos/mixstream-pro.json
    resources/mapeos/mc4000.json
    resources/mapeos/mc7000.json
    resources/mapeos/mc6000mk2.json
    resources/mapeos/mixage.json
    resources/mapeos/teclado-pads.json
    resources/i18n/en.json
)
# Rutas de recursos resultantes: qrc:/JockerMX/qml/... y qrc:/JockerMX/resources/...

target_include_directories(jocker-mx PRIVATE src src/app src/ui src/control)
target_include_directories(jocker-mx SYSTEM PRIVATE third_party/eigen)
target_compile_definitions(jocker-mx PRIVATE EIGEN_MPL2_ONLY)

# Modelo de stems (Spleeter 4 stems de Deezer, MIT) en el formato de Jocker-MX.
# Se genera con tools/export_stems_model.py; si no existe, la app funciona sin stems.
set(JOCKER_STEMS_MODEL "${CMAKE_SOURCE_DIR}/models/jx-stems-4.bin" CACHE FILEPATH "Modelo de stems (jx-stems-4.bin)")
if(EXISTS "${JOCKER_STEMS_MODEL}")
  message(STATUS "Modelo de stems: ${JOCKER_STEMS_MODEL}")
  set(JOCKER_HAVE_STEMS_MODEL ON)
  if(APPLE)
    set_source_files_properties("${JOCKER_STEMS_MODEL}" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/models")
    target_sources(jocker-mx PRIVATE "${JOCKER_STEMS_MODEL}")
  elseif(ANDROID)
    file(COPY "${JOCKER_STEMS_MODEL}" DESTINATION "${CMAKE_SOURCE_DIR}/android/assets/models")
  else()
    # Para ejecutar desde la carpeta de compilación
    file(COPY "${JOCKER_STEMS_MODEL}" DESTINATION "${CMAKE_BINARY_DIR}/models")
  endif()
else()
  message(WARNING "Sin modelo de stems: la separación de voz/instrumentos estará desactivada")
endif()
target_compile_definitions(jocker-mx PRIVATE JOCKER_VERSION="${JOCKER_VERSION_STRING}" JOCKER_BROADCAST_VERSION="${JOCKER_VERSION_STRING}")
if(MSVC)
  target_compile_definitions(jocker-mx PRIVATE _USE_MATH_DEFINES NOMINMAX)
endif()
target_link_libraries(jocker-mx PRIVATE
  Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Concurrent Qt6::Sql Qt6::Network rubberband miniaudio rtmidi jxplatformdec jxopus jxshine jxqr jxh264 jxfaac jxlink jxsrt jxhid jxclap)

set_target_properties(jocker-mx PROPERTIES
  OUTPUT_NAME "jocker-mx"
  MACOSX_BUNDLE_BUNDLE_NAME "Jocker-MX"
  MACOSX_BUNDLE_GUI_IDENTIFIER "org.jockermx.app"
  MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
  MACOSX_BUNDLE_ICON_FILE "jocker-mx.icns"
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/packaging/macos/Info.plist.in")   # permisos: cámara, red local

if(APPLE)
  set_target_properties(jocker-mx PROPERTIES OUTPUT_NAME "Jocker-MX")
  set(APP_ICNS ${CMAKE_SOURCE_DIR}/assets/icons/jocker-mx.icns)
  set_source_files_properties(${APP_ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
  target_sources(jocker-mx PRIVATE ${APP_ICNS})
endif()
if(WIN32)
  target_sources(jocker-mx PRIVATE packaging/windows/jocker-mx.rc)
endif()

# --- Android ---------------------------------------------------------------
if(ANDROID)
  set_target_properties(jocker-mx PROPERTIES
    QT_ANDROID_PACKAGE_NAME "org.jockermx.app"
    QT_ANDROID_APP_NAME "Jocker-MX"
    QT_ANDROID_VERSION_NAME "${JOCKER_VERSION_STRING}"
    QT_ANDROID_VERSION_CODE 10
    QT_ANDROID_TARGET_SDK_VERSION 34
    QT_ANDROID_MIN_SDK_VERSION 28
    QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_SOURCE_DIR}/android")
  target_link_libraries(jocker-mx PRIVATE Qt6::CorePrivate)
  # OpenSSL para rtmps:// (Facebook): en Android, Qt sólo tiene ese motor TLS (github.com/KDAB/android_openssl)
  if(ANDROID_OPENSSL_DIR AND EXISTS "${ANDROID_OPENSSL_DIR}/android_openssl.cmake")
    include("${ANDROID_OPENSSL_DIR}/android_openssl.cmake")
    add_android_openssl_libraries(jocker-mx)
  endif()
endif()

# --- Instalación y paquetes -------------------------------------------------
include(GNUInstallDirs)
install(TARGETS jocker-mx
  BUNDLE DESTINATION .
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})

# Windows y macOS: incluir Qt y módulos QML dentro del instalador (Qt ≥ 6.5)
if((WIN32 OR APPLE) AND Qt6_VERSION VERSION_GREATER_EQUAL 6.5)
  qt_generate_deploy_qml_app_script(
    TARGET jocker-mx
    OUTPUT_SCRIPT JOCKER_DEPLOY_SCRIPT
    NO_UNSUPPORTED_PLATFORM_ERROR)
  install(SCRIPT ${JOCKER_DEPLOY_SCRIPT})
  if(APPLE)
    # Firma tras el despliegue (obligatoria en Apple Silicon; macdeployqt modifica las bibliotecas).
    # Con JX_MAC_SIGN_IDENTITY («Developer ID Application: …») se firma para notarizar; si no, firma ad-hoc.
    install(CODE "set(_jx_entitlements \"${CMAKE_SOURCE_DIR}/packaging/macos/entitlements.plist\")")
    install(CODE [[
      set(_app "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/Jocker-MX.app")
      set(_id "$ENV{JX_MAC_SIGN_IDENTITY}")
      if(_id)
        message(STATUS "Firmando con ${_id} (hardened runtime) ${_app}")
        execute_process(COMMAND codesign --force --deep --options runtime --timestamp
                                --entitlements "${_jx_entitlements}" --sign "${_id}" "${_app}" RESULT_VARIABLE _rc)
      else()
        message(STATUS "Firmando (ad-hoc) ${_app}")
        execute_process(COMMAND codesign --force --deep --sign - "${_app}" RESULT_VARIABLE _rc)
      endif()
      if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "codesign falló")
      endif()
    ]])
  endif()
endif()

if(JOCKER_HAVE_STEMS_MODEL AND NOT APPLE AND NOT ANDROID)
  if(WIN32)
    install(FILES "${JOCKER_STEMS_MODEL}" DESTINATION ${CMAKE_INSTALL_BINDIR}/models)
  else()
    install(FILES "${JOCKER_STEMS_MODEL}" DESTINATION ${CMAKE_INSTALL_DATADIR}/jocker-mx/models)
  endif()
endif()

if(UNIX AND NOT APPLE)
  install(FILES packaging/linux/jocker-mx.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  foreach(size 16 24 32 48 64 128 256 512)
    install(FILES assets/icons/jocker-mx-${size}.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps
            RENAME jocker-mx.png)
  endforeach()
  install(FILES LICENSE README.md DESTINATION ${CMAKE_INSTALL_DOCDIR})
endif()

set(CPACK_PACKAGE_NAME "jocker-mx")
set(CPACK_PACKAGE_VENDOR "Jocker-MX")
set(CPACK_PACKAGE_CONTACT "Santiago Miguel <chago2850@gmail.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Software DJ libre: decks, mezclador, sync, key lock, loops y cues")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/chago2850-blip/Jocker-MX")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "Jocker-MX")
set(CPACK_PACKAGE_FILE_NAME "jocker-mx-${JOCKER_VERSION_STRING}-${CMAKE_SYSTEM_NAME}")
set(CPACK_DMG_VOLUME_NAME "Jocker-MX")
set(CPACK_PACKAGE_EXECUTABLES "jocker-mx" "Jocker-MX")
# Debian / Ubuntu
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION "sound")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, qml6-module-qtquick-dialogs, qml6-module-qtquick-window, qml6-module-qtqml-workerscript, qml6-module-qtquick-templates, qml6-module-qt-labs-folderlistmodel, libqt6sql6-sqlite, libqt6multimedia6")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "gstreamer1.0-plugins-good, gstreamer1.0-libav")
# Fedora / openSUSE
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
set(CPACK_RPM_PACKAGE_LICENSE "GPL-3.0-or-later")
set(CPACK_RPM_PACKAGE_GROUP "Applications/Multimedia")
set(CPACK_RPM_PACKAGE_AUTOREQ OFF)
set(CPACK_RPM_PACKAGE_REQUIRES "qt6-qtbase >= 6.4, qt6-qtdeclarative >= 6.4, qt6-qtmultimedia >= 6.4, (libavcodec-free or ffmpeg-libs), (libavformat-free or ffmpeg-libs), (libswresample-free or ffmpeg-libs)")
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION /usr/share/applications /usr/share/icons /usr/share/icons/hicolor)
# Windows (NSIS)
set(CPACK_NSIS_DISPLAY_NAME "Jocker-MX")
set(CPACK_NSIS_PACKAGE_NAME "Jocker-MX")
set(CPACK_NSIS_MUI_ICON "${CMAKE_SOURCE_DIR}/assets/icons/jocker-mx.ico")
set(CPACK_NSIS_INSTALLED_ICON_NAME "bin\\\\jocker-mx.exe")
set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
set(CPACK_NSIS_CREATE_ICONS_EXTRA "CreateShortCut '$DESKTOP\\\\Jocker-MX.lnk' '$INSTDIR\\\\bin\\\\jocker-mx.exe'")
set(CPACK_NSIS_DELETE_ICONS_EXTRA "Delete '$DESKTOP\\\\Jocker-MX.lnk'")
include(CPack)

# --- Pruebas ----------------------------------------------------------------
option(JOCKER_BUILD_TESTS "Compilar pruebas" ON)
if(JOCKER_BUILD_TESTS)
  enable_testing()
  add_executable(jx-tests
    tests/engine_tests.cpp
    src/engine/Deck.cpp src/engine/AudioEngine.cpp src/engine/Effects.cpp src/engine/ClapPlugin.cpp src/engine/Sampler.cpp src/engine/Recorder.cpp src/engine/MicChannel.cpp src/engine/MicInput.cpp
    src/engine/Timecode.cpp src/engine/DvsInput.cpp src/app/DvsController.h src/app/DvsController.cpp
    src/app/Language.h src/app/Language.cpp
    src/analysis/Analyzer.cpp src/analysis/KeyDetector.cpp src/analysis/Structure.cpp src/analysis/PlatformDecoder.cpp
    src/karaoke/Cdg.cpp src/karaoke/Lrc.cpp src/karaoke/Midi.cpp
    src/video/DeckVideo.h src/video/DeckVideo.cpp
    src/broadcast/Encoders.h src/broadcast/Encoders.cpp
    src/broadcast/Broadcaster.h src/broadcast/Broadcaster.cpp
    src/broadcast/LocalRadio.h src/broadcast/LocalRadio.cpp
    src/requests/RequestServer.h src/requests/RequestServer.cpp
    src/assistant/Suggester.h src/assistant/Suggester.cpp
    src/assistant/LyricsFinder.h src/assistant/LyricsFinder.cpp
    src/ui/QrItem.h src/ui/QrItem.cpp
    src/visuals/Spectrum.h src/visuals/Spectrum.cpp
    src/visuals/VisualRenderer.h src/visuals/VisualRenderer.cpp
    src/app/VisualController.h src/app/VisualController.cpp
    src/video/VideoPaint.h src/video/VideoPaint.cpp
    src/video/CameraOverlay.h src/video/CameraOverlay.cpp
    src/app/CameraController.h src/app/CameraController.cpp
    src/app/MicController.h src/app/MicController.cpp
    src/stream/Amf0.h src/stream/Amf0.cpp
    src/stream/Flv.h src/stream/Flv.cpp
    src/stream/Mp4.h src/stream/Mp4.cpp
    src/stream/Rtmp.h src/stream/Rtmp.cpp
    src/stream/MpegTs.h src/stream/MpegTs.cpp
    src/stream/SrtSender.h src/stream/SrtSender.cpp
    src/stream/MediaEncoders.h src/stream/MediaEncoders.cpp
    src/stream/VideoStreamer.h src/stream/VideoStreamer.cpp
    src/app/StreamController.h src/app/StreamController.cpp
    src/library/TagReader.cpp src/library/LibraryDb.cpp src/library/Importers.h src/library/Importers.cpp
    src/remote/RemoteServer.h src/remote/RemoteServer.cpp
    src/app/RemoteController.h src/app/RemoteController.cpp
    src/app/SandboxController.h src/app/SandboxController.cpp
    src/app/LinkController.h src/app/LinkController.cpp
    src/app/LightsController.h src/app/LightsController.cpp
    src/app/UpdateChecker.h src/app/UpdateChecker.cpp
    src/app/CrashLog.h src/app/CrashLog.cpp
    src/stems/StemModel.cpp src/stems/StemSeparator.cpp src/stems/StemsService.h src/stems/StemsService.cpp
    src/app/DeckController.h src/app/DeckController.cpp
    src/app/Mixer.h src/app/Mixer.cpp
    src/control/MidiManager.h src/control/MidiManager.cpp
    src/control/HidManager.h src/control/HidManager.cpp
    src/app/SamplerController.h src/app/SamplerController.cpp
    src/app/RecordingController.h src/app/RecordingController.cpp
    src/app/AutomixPlan.h src/app/AutomixPlan.cpp
    src/app/AutomixController.h src/app/AutomixController.cpp
    src/app/EventScheduler.h src/app/EventScheduler.cpp
    src/app/KaraokeController.h src/app/KaraokeController.cpp)
  target_include_directories(jx-tests PRIVATE src src/app src/control)
  target_compile_definitions(jx-tests PRIVATE JX_TEST_DATA_DIR="${CMAKE_SOURCE_DIR}/tests/data" EIGEN_MPL2_ONLY JOCKER_BROADCAST_VERSION="${JOCKER_VERSION_STRING}")
  target_include_directories(jx-tests SYSTEM PRIVATE third_party/eigen)
  if(MSVC)
    target_compile_definitions(jx-tests PRIVATE _USE_MATH_DEFINES NOMINMAX)
    # main() de las pruebas es una sola función larga: en Windows la pila por defecto (1 MB) no alcanza
    target_link_options(jx-tests PRIVATE /STACK:8388608)
  endif()
  target_link_libraries(jx-tests PRIVATE jxopus jxshine jxqr jxh264 jxfaac Qt6::Quick Qt6::Network Qt6::Core Qt6::Gui Qt6::Qml Qt6::Concurrent Qt6::Sql rubberband miniaudio rtmidi jxplatformdec jxlink jxsrt jxhid jxclap)
  # Efecto CLAP de prueba (se carga desde las pruebas del motor)
  add_library(jx-test-gain MODULE tests/clap/jx_test_gain.c)
  target_link_libraries(jx-test-gain PRIVATE jxclap)
  set_target_properties(jx-test-gain PROPERTIES PREFIX "" SUFFIX ".clap" C_VISIBILITY_PRESET hidden)
  add_dependencies(jx-tests jx-test-gain)
  target_compile_definitions(jx-tests PRIVATE JX_TEST_CLAP_DIR="$<TARGET_FILE_DIR:jx-test-gain>")
  add_test(NAME motor COMMAND jx-tests)
endif()
