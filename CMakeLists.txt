cmake_minimum_required(VERSION 3.22)

project(StringTheory VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# JUCE
#
# Windows used a directory junction at ./JUCE.  On this machine JUCE lives in
# ~/dev/JUCE, so the path is resolved in one place and can be overridden:
#     cmake -DST_JUCE_DIR=/path/to/JUCE ..
# ---------------------------------------------------------------------------
set(ST_JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JUCE" CACHE PATH "JUCE source tree")
if (NOT EXISTS "${ST_JUCE_DIR}/CMakeLists.txt")
    set(ST_JUCE_DIR "/Users/ryanhsu/dev/JUCE")
endif()
message(STATUS "StringTheory: JUCE = ${ST_JUCE_DIR}")
add_subdirectory("${ST_JUCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# Platform: iOS ships a single app; desktop keeps the plug-in formats.
# ---------------------------------------------------------------------------
if (IOS OR CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(ST_FORMATS Standalone)
    set(ST_IS_IOS TRUE)
else()
    set(ST_FORMATS VST3 AU Standalone)
    set(ST_IS_IOS FALSE)
endif()

juce_add_plugin(StringTheory
    COMPANY_NAME              "Ryan Hsu"
    IS_SYNTH                  TRUE           # built-in string synth + MIDI out
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         TRUE           # per-voice channel MIDI out to the host
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD   FALSE
    PLUGIN_MANUFACTURER_CODE  Ryhs
    PLUGIN_CODE               Stth
    BUNDLE_ID                 com.ryanhsu.stringtheory
    FORMATS                   ${ST_FORMATS}
    PRODUCT_NAME              "String Theory"
    IPHONEOS_DEPLOYMENT_TARGET 16.0
    ICON_BIG                  "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon-1024.png"
    ICON_SMALL                "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon-256.png"
)

if (ST_IS_IOS)
    #  The layout is portrait: the plate is square and the controls sit under
    #  it, so landscape has nothing to show. Lock it and keep the app
    #  full-screen (no Split View).
    set_target_properties(StringTheory PROPERTIES
        JUCE_XCODE_EXTRA_PLIST_ENTRIES
        "<key>UISupportedInterfaceOrientations</key><array><string>UIInterfaceOrientationPortrait</string></array>\
<key>UISupportedInterfaceOrientations~ipad</key><array><string>UIInterfaceOrientationPortrait</string></array>\
<key>UIRequiresFullScreen</key><true/>")
endif()

target_compile_definitions(StringTheory PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

if (MSVC)
    target_compile_definitions(StringTheory PUBLIC
        # Subpixel (ClearType) text on Windows. The UI is an opaque paper plate,
        # so fringing cannot occur; small letterspaced caps read much sharper.
        JUCE_USE_CLEARTYPE_TEXT=1
    )
endif()

if (MSVC)
    target_compile_options(StringTheory PRIVATE /utf-8)

    # ---- icon + version resource -------------------------------------------
    # JUCE's own path (ICON_BIG -> juceaide -> writeWinIcon) only ever emits
    # 16/32/48/256 px, all downscaled from a single image. Six concentric
    # strings cannot survive that: at 16 px they collapse into a grey smear.
    # The .rc is therefore taken over through JUCE_USER_DEFINED_RC_FILE so the
    # hand-drawn multi-resolution .ico is embedded verbatim -- 16..256 px,
    # with its own simplified face for every size below 64 px.
    set(ST_ICON_ICO "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.ico")
    if (EXISTS "${ST_ICON_ICO}")
        set(ST_VER_COMMA
            "${PROJECT_VERSION_MAJOR},${PROJECT_VERSION_MINOR},${PROJECT_VERSION_PATCH},0")
        set(ST_COMPANY "Ryan Hsu")
        set(ST_PRODUCT "String Theory")
        set(ST_VERSION "${PROJECT_VERSION}")

        set(ST_ICON_RC "${CMAKE_CURRENT_BINARY_DIR}/StringTheory_icon.rc")
        configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/StringTheory.rc.in"
                       "${ST_ICON_RC}" @ONLY)

        target_compile_definitions(StringTheory PRIVATE
            JUCE_USER_DEFINED_RC_FILE="${ST_ICON_RC}")
    else()
        message(WARNING "assets/icon.ico missing - building with JUCE's default icon")
    endif()
endif()

# ---------------------------------------------------------------------------
# Sources.  The iPad build swaps in its own editor: the desktop page is a
# 800 x 1250 fixed sheet designed around a mouse, and it needs a different
# geometry (and different gestures) to be usable with a finger.
# ---------------------------------------------------------------------------
if (ST_IS_IOS)
    #  PluginEditor.cpp still builds: it holds the shared plate components
    #  (ChoiceBox / MiniButton / ParamStrip / DragValue / StageView). Only the
    #  desktop StringTheoryEditor inside it is compiled out on iOS.
    target_sources(StringTheory PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/PluginEditorIOS.cpp
    )
else()
    target_sources(StringTheory PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
    )
endif()

target_include_directories(StringTheory PRIVATE Source)

target_link_libraries(StringTheory
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ---- offscreen layout check for the iPad editor ----------------------------
#   cmake -B build-preview -DST_IOS_UI_PREVIEW=ON
#   cmake --build build-preview --target StringTheoryUIPreview
option(ST_IOS_UI_PREVIEW "Build the iPad editor on macOS, for offscreen layout checks" OFF)
if (ST_IOS_UI_PREVIEW AND NOT ST_IS_IOS)
    #  The iPad editor is a plain JUCE component; rendering it on the desktop
    #  is how the layout gets checked without a simulator runtime.
    target_sources(StringTheory PRIVATE Source/PluginEditorIOS.cpp)
    target_compile_definitions(StringTheory PUBLIC ST_IOS_UI_PREVIEW=1)

    juce_add_console_app(StringTheoryUIPreview PRODUCT_NAME "StringTheoryUIPreview")
    target_sources(StringTheoryUIPreview PRIVATE
        tools/ui_preview.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/PluginEditorIOS.cpp)
    target_include_directories(StringTheoryUIPreview PRIVATE Source)
    target_compile_definitions(StringTheoryUIPreview PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_STANDALONE_APPLICATION=1
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1
        JUCE_DISPLAY_SPLASH_SCREEN=0
        ST_IOS_UI_PREVIEW=1
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(StringTheoryUIPreview PRIVATE
        juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra)
endif()

# ---- offline verification (off by default, never part of the plugin) --------
#   cmake -B build -DST_BUILD_TESTS=ON
#   cmake --build build --config Release --target StringAudioCheck
option(ST_BUILD_TESTS "Build the offline audio verification tool" OFF)
if (ST_BUILD_TESTS AND NOT ST_IS_IOS)
    juce_add_console_app(StringAudioCheck PRODUCT_NAME "StringAudioCheck")
    target_sources(StringAudioCheck PRIVATE
        tools/audio_check.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)
    target_include_directories(StringAudioCheck PRIVATE Source)
    target_compile_definitions(StringAudioCheck PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_STANDALONE_APPLICATION=1
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1
        JUCE_DISPLAY_SPLASH_SCREEN=0
    )
    if (MSVC)
        target_compile_options(StringAudioCheck PRIVATE /utf-8)
    endif()
    target_link_libraries(StringAudioCheck PRIVATE juce::juce_audio_utils juce::juce_dsp)
endif()
